#pragma once
// CSV output for the admin exports.
// A cell that starts with = + - @ (or a tab / carriage return) would be run as a formula by Excel
// ("CSV injection"), so such text gets a leading apostrophe. Plain numbers are left alone.
#include <string>
#include <vector>

namespace csv {

inline const char* bom() { return "\xEF\xBB\xBF"; }  // lets Excel read Arabic (UTF-8) correctly

inline bool looksNumeric(const std::string& s) {
  std::size_t i = 0;
  if (i < s.size() && s[i] == '-') ++i;
  bool digits = false, dot = false;
  for (; i < s.size(); ++i) {
    if (s[i] >= '0' && s[i] <= '9') digits = true;
    else if (s[i] == '.' && !dot) dot = true;
    else return false;
  }
  return digits;
}

inline std::string field(const std::string& value) {
  std::string v = value;
  const bool risky = !v.empty() && (v[0] == '=' || v[0] == '+' || v[0] == '-' || v[0] == '@' || v[0] == '\t' || v[0] == '\r');
  if (risky && !looksNumeric(v)) v = "'" + v;
  if (v.find_first_of(",\"\n\r") == std::string::npos) return v;
  std::string out = "\"";
  for (char c : v) {
    if (c == '"') out += "\"\"";
    else out += c;
  }
  out += "\"";
  return out;
}

inline std::string line(const std::vector<std::string>& cells) {
  std::string out;
  for (std::size_t i = 0; i < cells.size(); ++i) {
    if (i) out += ",";
    out += field(cells[i]);
  }
  return out + "\r\n";
}

}  // namespace csv
