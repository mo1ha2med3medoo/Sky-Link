#pragma once
#include <nlohmann/json.hpp>

#include "core/api_error.hpp"
#include "core/validation.hpp"

// Throws 400 VALIDATION_ERROR with a per-field list when the validator has errors.
inline void ensureValid(const validation::Validator& v) {
  if (v.ok()) return;
  nlohmann::json details = nlohmann::json::array();
  for (const auto& e : v.errors()) {
    nlohmann::json item;
    item["field"] = e.field;
    item["message"] = e.message;
    details.push_back(item);
  }
  throw ApiError(400, "VALIDATION_ERROR", "One or more fields are invalid", details);
}
