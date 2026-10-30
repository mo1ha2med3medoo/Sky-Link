#pragma once
#include <string>

#include <crow.h>
#include <nlohmann/json.hpp>

// Every API response is JSON. Errors always look like:
// { "error": { "code": "VALIDATION_ERROR", "message": "..." } }
inline crow::response jsonResponse(int status, const nlohmann::json& body) {
  crow::response r(status, body.dump());
  r.set_header("Content-Type", "application/json; charset=utf-8");
  return r;
}

inline crow::response jsonError(int status, const std::string& code, const std::string& message) {
  return jsonResponse(status, {{"error", {{"code", code}, {"message", message}}}});
}
