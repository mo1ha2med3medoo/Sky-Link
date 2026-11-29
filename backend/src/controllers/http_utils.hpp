#pragma once
// Shared helpers for controllers: error handling, JSON body and query parsing, token checks.
#include <chrono>
#include <exception>
#include <initializer_list>
#include <optional>
#include <string>

#include "app_context.hpp"
#include "core/api_error.hpp"
#include "core/app.hpp"
#include "core/errors.hpp"
#include "core/jwt.hpp"
#include "core/logger.hpp"
#include "core/validation.hpp"

inline crow::response apiErrorResponse(const ApiError& e) {
  nlohmann::json err;
  err["code"] = e.code();
  err["message"] = e.what();
  if (!e.details().is_null()) err["details"] = e.details();
  nlohmann::json body;
  body["error"] = err;
  crow::response r(e.status(), body.dump());
  r.set_header("Content-Type", "application/json; charset=utf-8");
  applySecurityHeaders(r);
  if (e.retryAfterSeconds() > 0) r.set_header("Retry-After", std::to_string(e.retryAfterSeconds()));
  return r;
}

// Runs a handler and turns exceptions into the standard JSON error response.
// Unexpected errors are logged with their real message but the client only sees a generic one.
template <class F>
crow::response guarded(F&& handler) {
  try {
    return handler();
  } catch (const ApiError& e) {
    return apiErrorResponse(e);
  } catch (const std::exception& e) {
    logx::error(std::string("Unhandled error: ") + e.what());
    return jsonError(500, "INTERNAL_ERROR", "Unexpected server error");
  } catch (...) {
    logx::error("Unhandled non-standard exception");
    return jsonError(500, "INTERNAL_ERROR", "Unexpected server error");
  }
}

// The biggest JSON body any endpoint accepts (a chat with 30 long messages is about 120 KB).
constexpr std::size_t kMaxBodyBytes = 256 * 1024;

inline nlohmann::json parseJsonBody(const crow::request& req) {
  if (req.body.size() > kMaxBodyBytes) throw ApiError(413, "PAYLOAD_TOO_LARGE", "The request is too large");
  nlohmann::json j = nlohmann::json::parse(req.body, nullptr, false);
  if (j.is_discarded() || !j.is_object()) throw ApiError(400, "INVALID_JSON", "Request body must be a JSON object");
  return j;
}

inline std::string queryString(const crow::request& req, const char* name) {
  const char* v = req.url_params.get(name);
  return v ? std::string(v) : std::string();
}

[[noreturn]] inline void badQuery(const std::string& name, const std::string& message) {
  nlohmann::json details = nlohmann::json::array();
  nlohmann::json item;
  item["field"] = name;
  item["message"] = message;
  details.push_back(item);
  throw ApiError(400, "VALIDATION_ERROR", "One or more query parameters are invalid", details);
}

inline std::optional<int> queryInt(const crow::request& req, const char* name, bool required, int min = 1,
                                   int max = 1000000000) {
  const std::string v = queryString(req, name);
  if (v.empty()) {
    if (required) badQuery(name, std::string(name) + " is required");
    return std::nullopt;
  }
  if (v.size() > 9) badQuery(name, std::string(name) + " must be an integer");
  for (char c : v)
    if (c < '0' || c > '9') badQuery(name, std::string(name) + " must be an integer");
  const int n = std::stoi(v);
  if (n < min || n > max) badQuery(name, std::string(name) + " is out of range");
  return n;
}

inline std::optional<double> queryNumber(const crow::request& req, const char* name) {
  const std::string v = queryString(req, name);
  if (v.empty()) return std::nullopt;
  bool dot = false, digit = false;
  for (char c : v) {
    if (c == '.' && !dot) dot = true;
    else if (c >= '0' && c <= '9') digit = true;
    else badQuery(name, std::string(name) + " must be a number");
  }
  if (!digit || v.size() > 12) badQuery(name, std::string(name) + " must be a number");
  return std::stod(v);
}

// Checks "Authorization: Bearer <token>". When `roles` is not empty the token's role must be one of them.
inline jwt::Claims requireAuth(const crow::request& req, const AppContext& ctx,
                               std::initializer_list<const char*> roles = {}) {
  const std::string header = req.get_header_value("Authorization");
  const std::string prefix = "Bearer ";
  if (header.size() <= prefix.size() || validation::toLowerAscii(header.substr(0, prefix.size())) != "bearer ")
    throw ApiError(401, "UNAUTHORIZED", "Missing or invalid Authorization header");
  const long long now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  const auto claims = jwt::verify(header.substr(prefix.size()), ctx.auth.jwtSecret(), now);
  if (!claims) throw ApiError(401, "UNAUTHORIZED", "Invalid or expired token");
  if (roles.size() > 0) {
    bool allowed = false;
    for (const char* r : roles) allowed = allowed || claims->role == r;
    if (!allowed) throw ApiError(403, "FORBIDDEN", "You do not have permission for this action");
  }
  return *claims;
}
