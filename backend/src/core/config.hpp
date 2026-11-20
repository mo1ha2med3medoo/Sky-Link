#pragma once
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/crypto.hpp"
#include "core/logger.hpp"

// The AI assistant (chat). Keys are read from the environment only, never from the config file.
struct AiConfig {
  bool enabled = true;                                                                    // env AI_ENABLED=false turns the AI off (the offline FAQ still works)
  std::vector<std::string> groqModels = {"openai/gpt-oss-120b", "openai/gpt-oss-20b", "allam-2-7b"};  // tried in this order; env GROQ_MODELS=a,b,c
  std::string groqApiKey;                                                                 // env GROQ_API_KEY (free key from console.groq.com)
  std::string groqBaseUrl = "https://api.groq.com/openai/v1";
  std::string ollamaUrl = "http://localhost:11434";                                       // env OLLAMA_URL ("" turns Ollama off)
  std::string ollamaModel = "llama3.2:3b";                                                // env OLLAMA_MODEL
  int groqTimeoutSeconds = 12;
  int ollamaTimeoutSeconds = 30;
  int maxHistory = 8;          // earlier messages sent along with the question
  int maxMessageChars = 600;   // each message is cut to this length
  int rateMax = 30;            // messages per window for a signed-in user
  int rateMaxAnonymous = 12;   // messages per window for a visitor (per IP address)
  int rateWindowSeconds = 600;
};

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
  AiConfig ai;                 // "ai": { ... } in the config file, plus environment overrides
  nlohmann::json raw;          // full config, for modules added later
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

  if (cfg.raw.contains("ai") && cfg.raw["ai"].is_object()) {
    const nlohmann::json& a = cfg.raw["ai"];
    cfg.ai.enabled = a.value("enabled", cfg.ai.enabled);
    if (a.contains("groqModels") && a["groqModels"].is_array()) {
      cfg.ai.groqModels.clear();
      for (const auto& m : a["groqModels"])
        if (m.is_string()) cfg.ai.groqModels.push_back(m.get<std::string>());
    }
    cfg.ai.ollamaUrl = a.value("ollamaUrl", cfg.ai.ollamaUrl);
    cfg.ai.ollamaModel = a.value("ollamaModel", cfg.ai.ollamaModel);
    cfg.ai.groqTimeoutSeconds = a.value("groqTimeoutSeconds", cfg.ai.groqTimeoutSeconds);
    cfg.ai.ollamaTimeoutSeconds = a.value("ollamaTimeoutSeconds", cfg.ai.ollamaTimeoutSeconds);
    cfg.ai.maxHistory = a.value("maxHistory", cfg.ai.maxHistory);
    cfg.ai.rateMax = a.value("rateMax", cfg.ai.rateMax);
    cfg.ai.rateMaxAnonymous = a.value("rateMaxAnonymous", cfg.ai.rateMaxAnonymous);
    cfg.ai.rateWindowSeconds = a.value("rateWindowSeconds", cfg.ai.rateWindowSeconds);
  }
  cfg.ai.groqApiKey = envOr("GROQ_API_KEY");
  if (auto m = envOr("GROQ_MODELS"); !m.empty()) {
    cfg.ai.groqModels.clear();
    std::size_t start = 0;
    while (start <= m.size()) {
      std::size_t comma = m.find(',', start);
      if (comma == std::string::npos) comma = m.size();
      std::string name = m.substr(start, comma - start);
      while (!name.empty() && name.front() == ' ') name.erase(name.begin());
      while (!name.empty() && name.back() == ' ') name.pop_back();
      if (!name.empty()) cfg.ai.groqModels.push_back(name);
      start = comma + 1;
    }
  }
  if (std::getenv("OLLAMA_URL")) cfg.ai.ollamaUrl = envOr("OLLAMA_URL");
  if (auto m = envOr("OLLAMA_MODEL"); !m.empty()) cfg.ai.ollamaModel = m;
  if (auto e = envOr("AI_ENABLED"); !e.empty()) cfg.ai.enabled = !(e == "false" || e == "0" || e == "no");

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
