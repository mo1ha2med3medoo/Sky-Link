#pragma once
// Safe readers for request bodies: a missing key or a value of the wrong type never throws.
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

inline std::string jsonString(const nlohmann::json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j[key].is_string()) return std::string();
  return j[key].get<std::string>();
}

inline bool jsonHas(const nlohmann::json& j, const char* key) {
  return j.is_object() && j.contains(key) && !j[key].is_null();
}

// Present and an integer -> value; absent/null -> nullopt; wrong type -> `invalid` is set.
inline std::optional<long long> jsonInteger(const nlohmann::json& j, const char* key, bool& invalid) {
  if (!jsonHas(j, key)) return std::nullopt;
  if (!j[key].is_number_integer()) {
    invalid = true;
    return std::nullopt;
  }
  return j[key].get<long long>();
}
