#pragma once
// Tries the AI providers one after another until one answers. A provider that keeps failing is skipped
// for a while (a "circuit breaker"), so a dead service does not slow down every question. Once a question has
// used its time budget (45 seconds) no further provider is started.
//   401 / 403 / 404 (bad key or model)  -> skipped for 10 minutes
//   429 (rate limit)                    -> skipped for 30 seconds
//   other failures                      -> skipped for `cooldownSeconds` after `failuresToTrip` in a row
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ai/policy.hpp"

namespace ai {

struct ProviderResult {
  bool ok = false;
  std::string text;
  std::string error;   // short reason, never contains the message or any key
  int httpStatus = 0;  // 0 when the service could not be reached
};

class ChatProvider {
 public:
  virtual ~ChatProvider() = default;
  virtual std::string name() const = 0;   // "groq", "ollama"
  virtual std::string model() const = 0;
  virtual bool configured() const = 0;    // false when its key or address is missing
  virtual ProviderResult complete(const std::vector<ChatMessage>& messages) = 0;  // messages[0] is the system prompt
};

struct ChainAttempt {
  std::string provider, model, outcome;  // outcome: ok | skipped | not configured | failed
  int httpStatus = 0;
};

struct ChainResult {
  bool ok = false;
  std::string text, provider, model;
  std::vector<ChainAttempt> attempts;
};

class ProviderChain {
 public:
  using Clock = std::function<long long()>;
  static long long steadySeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  }

  explicit ProviderChain(std::vector<std::shared_ptr<ChatProvider>> providers, Clock clock = &ProviderChain::steadySeconds, int failuresToTrip = 3,
                         int cooldownSeconds = 60, int budgetSeconds = 45)
      : providers_(std::move(providers)), clock_(std::move(clock)), trip_(failuresToTrip), cooldown_(cooldownSeconds), budget_(budgetSeconds), states_(providers_.size()) {}

  ChainResult run(const std::vector<ChatMessage>& messages) {
    ChainResult result;
    const long long started = clock_();
    for (std::size_t i = 0; i < providers_.size(); ++i) {
      ChatProvider& p = *providers_[i];
      ChainAttempt attempt{p.name(), p.model(), "", 0};
      if (clock_() - started >= budget_ && !result.attempts.empty()) {  // out of time: stop trying, the FAQ answers
        attempt.outcome = "skipped";
        result.attempts.push_back(attempt);
        continue;
      }
      if (!p.configured()) {
        attempt.outcome = "not configured";
        result.attempts.push_back(attempt);
        continue;
      }
      {
        std::lock_guard<std::mutex> lock(m_);
        if (states_[i].blockedUntil > clock_()) {
          attempt.outcome = "skipped";
          result.attempts.push_back(attempt);
          continue;
        }
      }
      ProviderResult r;
      try {
        r = p.complete(messages);
      } catch (const std::exception& e) {
        r.ok = false;
        r.error = std::string("exception: ") + e.what();
      }
      if (r.ok && algo::text::normalize(r.text).empty()) {
        r.ok = false;
        r.error = "empty answer";
      }
      attempt.httpStatus = r.httpStatus;
      if (r.ok) {
        {
          std::lock_guard<std::mutex> lock(m_);
          states_[i].failures = 0;
          states_[i].blockedUntil = 0;
        }
        attempt.outcome = "ok";
        result.attempts.push_back(attempt);
        result.ok = true;
        result.text = r.text;
        result.provider = p.name();
        result.model = p.model();
        return result;
      }
      attempt.outcome = "failed";
      result.attempts.push_back(attempt);
      recordFailure(i, r.httpStatus);
    }
    return result;
  }

  // Providers that have what they need to run (for the status endpoint).
  std::vector<std::string> configuredProviders() const {
    std::vector<std::string> names;
    for (const auto& p : providers_) {
      if (!p->configured()) continue;
      bool seen = false;
      for (const auto& n : names) seen = seen || n == p->name();
      if (!seen) names.push_back(p->name());
    }
    return names;
  }

 private:
  struct State {
    int failures = 0;
    long long blockedUntil = 0;
  };

  void recordFailure(std::size_t i, int status) {
    std::lock_guard<std::mutex> lock(m_);
    State& s = states_[i];
    const long long now = clock_();
    if (status == 401 || status == 403 || status == 404) {
      s.blockedUntil = now + 600;
    } else if (status == 429) {
      s.blockedUntil = now + 30;
    } else if (++s.failures >= trip_) {
      s.blockedUntil = now + cooldown_;
      s.failures = 0;
    }
  }

  std::vector<std::shared_ptr<ChatProvider>> providers_;
  Clock clock_;
  int trip_, cooldown_, budget_;
  std::mutex m_;
  std::vector<State> states_;
};

}  // namespace ai
