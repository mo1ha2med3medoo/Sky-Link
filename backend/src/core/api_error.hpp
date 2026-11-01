#pragma once
// Exception used by services to report an error to the client. The controller layer turns it into
// { "error": { "code": "...", "message": "...", "details": ... } } with the matching HTTP status.
#include <stdexcept>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

class ApiError : public std::runtime_error {
 public:
  ApiError(int status, std::string code, const std::string& message, nlohmann::json details = nullptr,
           int retryAfterSeconds = 0)
      : std::runtime_error(message),
        status_(status),
        code_(std::move(code)),
        details_(std::move(details)),
        retryAfter_(retryAfterSeconds) {}

  int status() const { return status_; }
  const std::string& code() const { return code_; }
  const nlohmann::json& details() const { return details_; }
  int retryAfterSeconds() const { return retryAfter_; }

 private:
  int status_;
  std::string code_;
  nlohmann::json details_;
  int retryAfter_;
};
