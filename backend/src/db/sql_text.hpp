#pragma once
// Unicode text and the narrow ODBC API.
// nanodbc (built without Unicode) would turn Arabic into '?'. So:
//   * reading an NVARCHAR column:   SELECT nvarcharOut("co.NameAr")   -> hex of UTF-16LE (VARCHAR(8000)) -> fromHexUtf16()
//   * writing an NVARCHAR value:    nlit(text) -> CAST(0x<hex> AS NVARCHAR(MAX)) placed in the SQL text.
// The literal contains only hex digits, so it cannot inject SQL.
#include <string>

#include "algorithms/text.hpp"

namespace db {

inline std::string hexUtf16(const std::string& utf8) {
  static const char* d = "0123456789ABCDEF";
  std::string out;
  auto unit = [&](unsigned u) {  // little endian: low byte first
    out.push_back(d[(u >> 4) & 15]);
    out.push_back(d[u & 15]);
    out.push_back(d[(u >> 12) & 15]);
    out.push_back(d[(u >> 8) & 15]);
  };
  for (char32_t cp : algo::text::decodeUtf8(utf8)) {
    if (cp >= 0x10000) {
      const unsigned v = static_cast<unsigned>(cp - 0x10000);
      unit(0xD800 + (v >> 10));
      unit(0xDC00 + (v & 0x3FF));
    } else {
      unit(static_cast<unsigned>(cp));
    }
  }
  return out;
}

inline std::string fromHexUtf16(const std::string& hex) {
  auto val = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 0;
  };
  std::string out;
  for (std::size_t i = 0; i + 4 <= hex.size();) {
    const unsigned u = static_cast<unsigned>((val(hex[i]) << 4) | val(hex[i + 1])) |
                       (static_cast<unsigned>((val(hex[i + 2]) << 4) | val(hex[i + 3])) << 8);
    i += 4;
    if (u >= 0xD800 && u < 0xDC00 && i + 4 <= hex.size()) {  // surrogate pair
      const unsigned lo = static_cast<unsigned>((val(hex[i]) << 4) | val(hex[i + 1])) |
                          (static_cast<unsigned>((val(hex[i + 2]) << 4) | val(hex[i + 3])) << 8);
      if (lo >= 0xDC00 && lo < 0xE000) {
        i += 4;
        algo::text::appendUtf8(out, static_cast<char32_t>(0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00)));
        continue;
      }
    }
    algo::text::appendUtf8(out, static_cast<char32_t>(u));
  }
  return out;
}

inline std::string nlit(const std::string& utf8) { return "CAST(0x" + hexUtf16(utf8) + " AS NVARCHAR(MAX))"; }
inline std::string nlitOrNull(const std::string& utf8) { return utf8.empty() ? "NULL" : nlit(utf8); }
// A bounded size (not MAX) matters: nanodbc reads MAX columns with SQLGetData, and the SQL Server driver
// rejects that (error 07009) when a normal bound column follows. Our longest NVARCHAR is 500 characters
// = 1000 bytes = 2000 hex digits, far below the 8000 limit.
inline std::string nvarcharOut(const std::string& expr) {
  return "CONVERT(VARCHAR(8000), CAST(" + expr + " AS VARBINARY(4000)), 2)";
}

}  // namespace db
