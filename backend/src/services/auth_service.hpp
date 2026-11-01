#pragma once
#include <string>

#include <nlohmann/json.hpp>

#include "core/rate_limiter.hpp"
#include "db/pool.hpp"
#include "models/models.hpp"

struct AuthResult {
  User user;
  std::string token;
};

class AuthService {
 public:
  AuthService(db::ConnectionPool& pool, std::string jwtSecret, int tokenTtlSeconds, int loginMaxFailures,
              int loginWindowSeconds);

  AuthResult registerUser(const nlohmann::json& body, const std::string& clientIp);
  AuthResult login(const nlohmann::json& body, const std::string& clientIp);
  User me(int userId);

  std::string issueToken(const User& user) const;
  const std::string& jwtSecret() const { return secret_; }
  int tokenTtlSeconds() const { return ttl_; }

 private:
  db::ConnectionPool& pool_;
  std::string secret_;
  int ttl_;
  AttemptLimiter loginByAccount_;  // failed logins per (ip, email)
  AttemptLimiter loginByIp_;       // failed logins per ip
  AttemptLimiter registerByIp_;    // registrations per ip
};
