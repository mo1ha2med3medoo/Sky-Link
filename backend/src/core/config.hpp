#pragma once
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

// Loads config/app.config.json, then lets environment variables override it.
// Secrets (API keys, JWT secret) are read from the environment only.
struct AppConfig {
  int port = 8080;
  std::string corsOrigin = "http://localhost:5173";
  std::string dbConnectionString;
  nlohmann::json raw;  // full config, for modules added later (ai, etc.)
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
  if (cfg.raw.contains("database"))
    cfg.dbConnectionString = cfg.raw["database"].value("connectionString", "");

  // Environment overrides
  if (auto p = envOr("PORT"); !p.empty()) cfg.port = std::stoi(p);
  if (auto c = envOr("DB_CONNECTION_STRING"); !c.empty()) cfg.dbConnectionString = c;
  return cfg;
}
