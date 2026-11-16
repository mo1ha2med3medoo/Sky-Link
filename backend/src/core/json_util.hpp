#pragma once
// Safe readers for request bodies: a missing key or a value of the wrong type never throws.
#include <optional>
#include <string>
#include <vector>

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

// A JSON number (integer or decimal). Absent/null -> nullopt; wrong type -> `invalid` is set.
inline std::optional<double> jsonNumber(const nlohmann::json& j, const char* key, bool& invalid) {
  if (!jsonHas(j, key)) return std::nullopt;
  if (!j[key].is_number()) {
    invalid = true;
    return std::nullopt;
  }
  return j[key].get<double>();
}

inline std::optional<bool> jsonBool(const nlohmann::json& j, const char* key, bool& invalid) {
  if (!jsonHas(j, key)) return std::nullopt;
  if (!j[key].is_boolean()) {
    invalid = true;
    return std::nullopt;
  }
  return j[key].get<bool>();
}

// An array of strings / of integers. Absent -> empty; wrong element type -> `invalid` is set.
inline std::vector<std::string> jsonStringArray(const nlohmann::json& j, const char* key, bool& invalid) {
  std::vector<std::string> out;
  if (!jsonHas(j, key)) return out;
  if (!j[key].is_array()) {
    invalid = true;
    return out;
  }
  for (const auto& x : j[key]) {
    if (!x.is_string()) {
      invalid = true;
      return {};
    }
    out.push_back(x.get<std::string>());
  }
  return out;
}

inline std::vector<long long> jsonIntArray(const nlohmann::json& j, const char* key, bool& invalid) {
  std::vector<long long> out;
  if (!jsonHas(j, key)) return out;
  if (!j[key].is_array()) {
    invalid = true;
    return out;
  }
  for (const auto& x : j[key]) {
    if (!x.is_number_integer()) {
      invalid = true;
      return {};
    }
    out.push_back(x.get<long long>());
  }
  return out;
}
