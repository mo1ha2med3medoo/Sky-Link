#pragma once
#include <string>

#include <crow.h>
#include <nlohmann/json.hpp>

// Every API response is JSON. Errors always look like:
// { "error": { "code": "VALIDATION_ERROR", "message": "..." } }
// Headers for every answer of the API: the browser must not guess types, frame the answer or cache personal data.
inline void applySecurityHeaders(crow::response& r) {
  r.set_header("X-Content-Type-Options", "nosniff");
  r.set_header("X-Frame-Options", "DENY");
  r.set_header("Referrer-Policy", "no-referrer");
  r.set_header("Cache-Control", "no-store");
}

inline crow::response jsonResponse(int status, const nlohmann::json& body) {
  crow::response r(status, body.dump());
  r.set_header("Content-Type", "application/json; charset=utf-8");
  applySecurityHeaders(r);
  return r;
}

inline crow::response jsonError(int status, const std::string& code, const std::string& message) {
  return jsonResponse(status, {{"error", {{"code", code}, {"message", message}}}});
}
