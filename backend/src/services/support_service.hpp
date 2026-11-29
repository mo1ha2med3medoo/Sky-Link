#pragma once
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ai/policy.hpp"
#include "core/rate_limiter.hpp"
#include "db/pool.hpp"

// Human support: an applicant escalates from the assistant, an agent claims the conversation and answers.
// Every change runs in one transaction and the rules (who may read, write, claim and close) are in support_rules.hpp.
class SupportService {
 public:
  explicit SupportService(db::ConnectionPool& pool, int maxMessagesPerMinute = 30) : pool_(pool), limiter_(maxMessagesPerMinute, 60) {}

  nlohmann::json status();  // { agentsOnline, waiting }: public, shown in the chat window

  // applicant
  nlohmann::json open(int userId, const std::string& language, const std::vector<ai::ChatMessage>& transcript, const std::string& firstMessage, int bookingId);
  nlohmann::json current(int userId);  // { conversation | null, messages }

  // applicant, agent or admin (the rules decide)
  nlohmann::json messages(int sessionId, int actorId, const std::string& role, int afterId);
  nlohmann::json post(int sessionId, int actorId, const std::string& role, const std::string& content);
  nlohmann::json close(int sessionId, int actorId, const std::string& role, int rating, const std::string& comment);

  // agent or admin
  nlohmann::json claim(int sessionId, int agentId, const std::string& role);
  nlohmann::json setNotes(int sessionId, int agentId, const std::string& role, const std::string& notes);
  nlohmann::json inbox(int agentId, const std::string& role, const std::string& scope);
  nlohmann::json availability(int agentId);
  nlohmann::json setAvailability(int agentId, bool online);

 private:
  template <class F>
  nlohmann::json tx(F&& work);

  db::ConnectionPool& pool_;
  AttemptLimiter limiter_;
};
