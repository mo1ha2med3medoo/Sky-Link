#pragma once
// Sliding-window attempt limiter (thread-safe). Used for failed logins and registrations.
//   record(key)  - remember an attempt now
//   blocked(key) - true when the key made >= maxAttempts within the window
//   reset(key)   - forget the key (e.g. after a successful login)
#include <chrono>
#include <cstddef>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

class AttemptLimiter {
 public:
  AttemptLimiter(int maxAttempts, int windowSeconds) : max_(maxAttempts), window_(windowSeconds) {}

  static long long nowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  }

  void record(const std::string& key, long long now = nowSeconds()) {
    std::lock_guard<std::mutex> lock(m_);
    auto& q = hits_[key];
    prune(q, now);
    q.push_back(now);
    if (hits_.size() > 20000) sweep(now);  // keep memory bounded under attack
  }

  bool blocked(const std::string& key, long long now = nowSeconds()) {
    std::lock_guard<std::mutex> lock(m_);
    auto it = hits_.find(key);
    if (it == hits_.end()) return false;
    prune(it->second, now);
    return static_cast<int>(it->second.size()) >= max_;
  }

  // Seconds until the oldest attempt leaves the window (0 when not blocked).
  int retryAfterSeconds(const std::string& key, long long now = nowSeconds()) {
    std::lock_guard<std::mutex> lock(m_);
    auto it = hits_.find(key);
    if (it == hits_.end()) return 0;
    prune(it->second, now);
    if (static_cast<int>(it->second.size()) < max_ || it->second.empty()) return 0;
    const long long wait = it->second.front() + window_ - now;
    return wait > 0 ? static_cast<int>(wait) : 1;
  }

  void reset(const std::string& key) {
    std::lock_guard<std::mutex> lock(m_);
    hits_.erase(key);
  }

 private:
  void prune(std::deque<long long>& q, long long now) const {
    while (!q.empty() && q.front() + window_ <= now) q.pop_front();
  }
  void sweep(long long now) {
    for (auto it = hits_.begin(); it != hits_.end();) {
      prune(it->second, now);
      it = it->second.empty() ? hits_.erase(it) : ++it;
    }
  }
  int max_;
  int window_;
  std::mutex m_;
  std::unordered_map<std::string, std::deque<long long>> hits_;
};
