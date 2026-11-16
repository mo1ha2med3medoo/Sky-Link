#pragma once
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

#include "core/crypto.hpp"
#include "core/logger.hpp"

// Loads config/app.config.json, then lets environment variables override it.
// Secrets (API keys, JWT secret) are read from the environment only.
struct AppConfig {
  int port = 8080;
  std::string corsOrigin = "http://localhost:5173";
  std::string dbConnectionString;
  int dbPoolSize = 8;
  int tokenTtlSeconds = 3600;  // "jwt": { "accessTokenMinutes": 60 }
  int loginMaxFailures = 5;    // "auth": { "loginMaxFailures": 5, "loginWindowMinutes": 15 }
  int loginWindowSeconds = 900;
  int reminderIntervalSeconds = 900;  // "reminders": { "intervalMinutes": 15, "windowHours": 24 }
  int reminderWindowHours = 24;
  std::string jwtSecret;       // env JWT_SECRET (a random one is generated if missing)
  nlohmann::json raw;          // full config, for modules added later (ai, etc.)
};

inline std::string envOr(const char* name, const std::string& fallback = "") {
  const char* v = std::getenv(name);
  return (v && *v) ? std::string(v) : fallback;
}

inline AppConfig loadConfig(const std::string& path) {
  std::ifstream f(path);
  if (!f) throw std::runtime_error("Cannot open config file: " + path);
  AppConfig cfg;
  cfg.raw = nlohmann::json::parse(f);
  cfg.port = cfg.raw.value("port", 8080);
  cfg.corsOrigin = cfg.raw.value("corsOrigin", cfg.corsOrigin);
  if (cfg.raw.contains("database") && cfg.raw["database"].is_object()) {
    cfg.dbConnectionString = cfg.raw["database"].value("connectionString", "");
    cfg.dbPoolSize = cfg.raw["database"].value("poolSize", cfg.dbPoolSize);
  }
  if (cfg.raw.contains("jwt") && cfg.raw["jwt"].is_object())
    cfg.tokenTtlSeconds = cfg.raw["jwt"].value("accessTokenMinutes", 60) * 60;
  if (cfg.raw.contains("auth") && cfg.raw["auth"].is_object()) {
    cfg.loginMaxFailures = cfg.raw["auth"].value("loginMaxFailures", cfg.loginMaxFailures);
    cfg.loginWindowSeconds = cfg.raw["auth"].value("loginWindowMinutes", 15) * 60;
  }

  if (cfg.raw.contains("reminders") && cfg.raw["reminders"].is_object()) {
    cfg.reminderIntervalSeconds = cfg.raw["reminders"].value("intervalMinutes", 15) * 60;
    cfg.reminderWindowHours = cfg.raw["reminders"].value("windowHours", cfg.reminderWindowHours);
  }

  // Environment overrides
  if (auto p = envOr("PORT"); !p.empty()) cfg.port = std::stoi(p);
  if (auto c = envOr("DB_CONNECTION_STRING"); !c.empty()) cfg.dbConnectionString = c;
  cfg.jwtSecret = envOr("JWT_SECRET");
  if (cfg.jwtSecret.size() < 16) {
    if (!cfg.jwtSecret.empty()) logx::warn("JWT_SECRET is shorter than 16 characters and was ignored");
    cfg.jwtSecret = crypto::toHex(crypto::randomBytes(32));
    logx::warn("JWT_SECRET is not set: using a random secret. Logins will stop working after a restart.");
  }
  return cfg;
}
