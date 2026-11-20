#pragma once
// Removes personal data from a message BEFORE it is sent to any outside AI service.
//   e-mail addresses -> [EMAIL]      booking references (VB-XXXXXXXX) -> [REF]
//   passport numbers -> [PASSPORT]   card numbers -> [CARD]   14-digit national ids -> [ID]
//   phone numbers -> [PHONE]         other long numbers -> [NUMBER]
//   "my name is X Y" / "اسمي X Y" -> [NAME]
// Dates, prices and short numbers (fees, days, years) are left alone. Pure string code.
#include <cstddef>
#include <string>
#include <unordered_set>

#include "algorithms/text.hpp"

namespace ai {

struct Redaction {
  std::string text;
  int replaced = 0;  // how many pieces were replaced (shown to the user as a privacy note)
};

namespace detail {

inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
inline bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool isAlnum(char c) { return isDigit(c) || isAlpha(c); }

// Arabic-Indic digits (U+0660..0669, U+06F0..06F9) -> ASCII, so "٠١٠٠..." is seen as a number.
inline std::string asciiDigits(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (std::size_t i = 0; i < in.size();) {
    const unsigned char c = static_cast<unsigned char>(in[i]);
    const unsigned char d = i + 1 < in.size() ? static_cast<unsigned char>(in[i + 1]) : 0;
    if (c == 0xD9 && d >= 0xA0 && d <= 0xA9) {
      out.push_back(static_cast<char>('0' + (d - 0xA0)));
      i += 2;
    } else if (c == 0xDB && d >= 0xB0 && d <= 0xB9) {
      out.push_back(static_cast<char>('0' + (d - 0xB0)));
      i += 2;
    } else {
      out.push_back(in[i]);
      ++i;
    }
  }
  return out;
}

inline bool luhnValid(const std::string& digits) {
  int sum = 0;
  bool dbl = false;
  for (std::size_t i = digits.size(); i-- > 0;) {
    int n = digits[i] - '0';
    if (dbl) {
      n *= 2;
      if (n > 9) n -= 9;
    }
    sum += n;
    dbl = !dbl;
  }
  return !digits.empty() && sum % 10 == 0;
}

inline std::string redactEmails(const std::string& s, int& count) {
  auto local = [](char c) { return isAlnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-'; };
  auto domain = [](char c) { return isAlnum(c) || c == '.' || c == '-'; };
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    if (s[i] == '@') {
      std::size_t l = out.size();
      while (l > 0 && local(out[l - 1])) --l;
      std::size_t r = i + 1;
      while (r < s.size() && domain(s[r])) ++r;
      std::size_t end = r;
      while (end > i + 1 && s[end - 1] == '.') --end;
      const std::string host = s.substr(i + 1, end - (i + 1));
      const std::size_t dot = host.rfind('.');
      bool ok = out.size() > l && dot != std::string::npos && dot > 0 && host.size() - dot - 1 >= 2;
      for (std::size_t k = dot == std::string::npos ? 0 : dot + 1; ok && k < host.size(); ++k) ok = isAlpha(host[k]);
      if (ok) {
        out.erase(l);
        out += "[EMAIL]";
        ++count;
        i = end;
        continue;
      }
    }
    out.push_back(s[i]);
    ++i;
  }
  return out;
}

// VB- followed by 6 to 8 letters or digits (any case), not part of a longer word.
inline std::string redactReferences(const std::string& s, int& count) {
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    const bool start = (s[i] == 'V' || s[i] == 'v') && i + 2 < s.size() && (s[i + 1] == 'B' || s[i + 1] == 'b') && s[i + 2] == '-' && (i == 0 || !isAlnum(s[i - 1]));
    if (start) {
      std::size_t j = i + 3;
      while (j < s.size() && isAlnum(s[j])) ++j;
      if (j - (i + 3) >= 6 && j - (i + 3) <= 8) {
        out += "[REF]";
        ++count;
        i = j;
        continue;
      }
    }
    out.push_back(s[i]);
    ++i;
  }
  return out;
}

// One or two letters followed by 6-9 digits: A12345678, AB1234567.
inline std::string redactPassports(const std::string& s, int& count) {
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    if (isAlpha(s[i]) && (i == 0 || !isAlnum(s[i - 1]))) {
      std::size_t j = i;
      while (j < s.size() && isAlpha(s[j])) ++j;
      const std::size_t letters = j - i;
      std::size_t k = j;
      while (k < s.size() && isDigit(s[k])) ++k;
      const std::size_t digits = k - j;
      if (letters <= 2 && digits >= 6 && digits <= 9 && (k >= s.size() || !isAlnum(s[k]))) {
        out += "[PASSPORT]";
        ++count;
        i = k;
        continue;
      }
    }
    out.push_back(s[i]);
    ++i;
  }
  return out;
}

inline bool looksLikeDate(const std::string& span) {
  // 2026-11-19, 2026.11.19 | 19-11-2026, 19.11.2026
  std::size_t g[3] = {0, 0, 0};
  int part = 0;
  for (char c : span) {
    if (isDigit(c)) {
      ++g[part];
    } else if (c == '-' || c == '.') {
      if (++part > 2) return false;
    } else {
      return false;
    }
  }
  if (part != 2) return false;
  auto in = [&](int i, std::size_t lo, std::size_t hi) { return g[i] >= lo && g[i] <= hi; };
  return (g[0] == 4 && in(1, 1, 2) && in(2, 1, 2)) || (in(0, 1, 2) && in(1, 1, 2) && g[2] == 4);
}

// Runs of digits (optionally with + at the start and single spaces, dashes or dots between groups).
inline std::string redactNumbers(const std::string& s, int& count) {
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    const bool plus = s[i] == '+' && i + 1 < s.size() && isDigit(s[i + 1]);
    if ((isDigit(s[i]) || plus) && (i == 0 || !isAlnum(s[i - 1]))) {
      std::size_t j = i + (plus ? 1 : 0);
      std::string digits;
      bool separated = false;
      while (j < s.size()) {
        if (isDigit(s[j])) {
          digits.push_back(s[j]);
          ++j;
        } else if ((s[j] == ' ' || s[j] == '-' || s[j] == '.') && j + 1 < s.size() && isDigit(s[j + 1]) && !digits.empty()) {
          separated = true;
          ++j;
        } else {
          break;
        }
      }
      if (j < s.size() && isAlpha(s[j])) {  // "2fast", "7days": part of a word, not a number
        out.append(s, i, j - i);
        i = j;
        continue;
      }
      const std::string span = s.substr(i, j - i);
      const std::size_t n = digits.size();
      std::string label;
      if (n >= 13 && n <= 19) label = luhnValid(digits) ? "[CARD]" : "[ID]";
      else if (n >= 20) label = "[NUMBER]";
      else if (n >= 7 && !looksLikeDate(span)) label = (plus || digits[0] == '0' || separated) ? "[PHONE]" : "[NUMBER]";
      if (!label.empty()) {
        out += label;
        ++count;
      } else {
        out += span;
      }
      i = j;
      continue;
    }
    out.push_back(s[i]);
    ++i;
  }
  return out;
}

inline bool isNameWordByte(unsigned char c) { return isAlpha(static_cast<char>(c)) || c >= 0x80 || c == '\'' || c == '-'; }

// After "my name is" / "اسمي" the next one or two words are a name (unless they are a common filler word).
inline std::string redactNames(const std::string& s, int& count) {
  static const std::unordered_set<std::string> stop = {"and", "i", "im", "my", "want", "need", "from", "am", "is", "the", "to", "for", "a", "an", "so", "but", "و",
                                                     "عايز", "عاوز", "عايزه", "اريد", "ابغي", "من", "في", "انا", "بدي", "محتاج", "لو", "بس", "ولكن"};
  std::string lower = s;
  for (char& c : lower)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
  struct Trigger {
    std::string text;
    bool ascii;
  };
  const Trigger triggers[] = {{"my name is", true}, {"\xD8\xA7\xD8\xB3\xD9\x85\xD9\x8A", false}, {"\xD8\xA7\xD8\xB3\xD9\x85\xD9\x89", false}};  // اسمي, اسمى
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    bool done = false;
    for (const Trigger& t : triggers) {
      const std::string& hay = t.ascii ? lower : s;
      if (hay.compare(i, t.text.size(), t.text) != 0) continue;
      if (t.ascii && i > 0 && isAlnum(s[i - 1])) continue;
      std::size_t p = i + t.text.size();
      out.append(s, i, t.text.size());
      std::size_t cursor = p;
      int words = 0;
      std::size_t lastEnd = p;
      while (words < 2) {
        std::size_t q = cursor;
        while (q < s.size() && s[q] == ' ') ++q;
        std::size_t e = q;
        while (e < s.size() && isNameWordByte(static_cast<unsigned char>(s[e]))) ++e;
        if (e == q) break;
        const std::string word = s.substr(q, e - q);
        if (stop.count(algo::text::normalize(word))) break;
        lastEnd = e;
        cursor = e;
        ++words;
      }
      if (words > 0) {
        out += " [NAME]";
        ++count;
        i = lastEnd;
      } else {
        i = p;
      }
      done = true;
      break;
    }
    if (done) continue;
    out.push_back(s[i]);
    ++i;
  }
  return out;
}

}  // namespace detail

inline Redaction redact(const std::string& input) {
  Redaction r;
  std::string s = detail::asciiDigits(input);
  s = detail::redactEmails(s, r.replaced);
  s = detail::redactReferences(s, r.replaced);
  s = detail::redactPassports(s, r.replaced);
  s = detail::redactNumbers(s, r.replaced);
  s = detail::redactNames(s, r.replaced);
  r.text = std::move(s);
  return r;
}

}  // namespace ai
