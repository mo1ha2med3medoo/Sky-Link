#pragma once
// Text helpers for searching Arabic and English names (no external libraries).
// normalize() makes "Cairo"/"CAIRO" and "أسوان"/"اسوان" compare equal.
#include <string>
#include <vector>

namespace algo::text {

// Decode UTF-8 into code points. Invalid bytes become U+FFFD. O(n).
inline std::vector<char32_t> decodeUtf8(const std::string& s) {
  std::vector<char32_t> out;
  out.reserve(s.size());
  const std::size_t n = s.size();
  std::size_t i = 0;
  while (i < n) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    char32_t cp = 0;
    std::size_t len = 1;
    if (c < 0x80) {
      cp = c;
    } else if ((c & 0xE0) == 0xC0) {
      cp = c & 0x1F;
      len = 2;
    } else if ((c & 0xF0) == 0xE0) {
      cp = c & 0x0F;
      len = 3;
    } else if ((c & 0xF8) == 0xF0) {
      cp = c & 0x07;
      len = 4;
    } else {
      out.push_back(0xFFFD);
      ++i;
      continue;
    }
    bool ok = (i + len <= n);
    for (std::size_t k = 1; ok && k < len; ++k) {
      const unsigned char cc = static_cast<unsigned char>(s[i + k]);
      if ((cc & 0xC0) != 0x80) ok = false;
      else cp = (cp << 6) | (cc & 0x3F);
    }
    if (!ok) {
      out.push_back(0xFFFD);
      ++i;
      continue;
    }
    out.push_back(cp);
    i += len;
  }
  return out;
}

inline void appendUtf8(std::string& out, char32_t cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

// Lower-case Latin letters, unify Arabic letter variants, drop Arabic diacritics and
// tatweel, map Arabic-Indic digits to ASCII, collapse and trim whitespace. O(n).
inline std::string normalize(const std::string& in) {
  std::string out;
  bool pendingSpace = false;
  for (char32_t cp : decodeUtf8(in)) {
    if ((cp >= 0x064B && cp <= 0x065F) || cp == 0x0670 || cp == 0x0640) continue;  // diacritics, tatweel
    if (cp >= 'A' && cp <= 'Z') cp += 32;
    else if (cp >= 0x00C0 && cp <= 0x00DE && cp != 0x00D7) cp += 32;               // Latin-1 capitals
    else if (cp == 0x0622 || cp == 0x0623 || cp == 0x0625 || cp == 0x0671) cp = 0x0627;  // alef variants -> ا
    else if (cp == 0x0649) cp = 0x064A;                                            // ى -> ي
    else if (cp == 0x0629) cp = 0x0647;                                            // ة -> ه
    else if (cp >= 0x0660 && cp <= 0x0669) cp = U'0' + (cp - 0x0660);             // Arabic-Indic digits
    else if (cp >= 0x06F0 && cp <= 0x06F9) cp = U'0' + (cp - 0x06F0);
    if (cp == U' ' || cp == U'\t' || cp == U'\n' || cp == U'\r' || cp == 0x00A0) {
      pendingSpace = !out.empty();
      continue;
    }
    if (pendingSpace) {
      out.push_back(' ');
      pendingSpace = false;
    }
    appendUtf8(out, cp);
  }
  return out;
}

// Split an already-normalized string into words. ASCII punctuation separates words;
// every non-ASCII character counts as a letter. O(n).
inline std::vector<std::string> tokenize(const std::string& normalized) {
  std::vector<std::string> tokens;
  std::string cur;
  for (unsigned char c : normalized) {
    const bool word = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c >= 0x80;
    if (word) {
      cur.push_back(static_cast<char>(c));
    } else if (!cur.empty()) {
      tokens.push_back(cur);
      cur.clear();
    }
  }
  if (!cur.empty()) tokens.push_back(cur);
  return tokens;
}

inline bool startsWith(const std::string& s, const std::string& prefix) {
  if (prefix.size() > s.size()) return false;
  for (std::size_t i = 0; i < prefix.size(); ++i)
    if (s[i] != prefix[i]) return false;
  return true;
}

}  // namespace algo::text
