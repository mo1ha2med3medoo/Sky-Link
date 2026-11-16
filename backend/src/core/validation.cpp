#include "core/validation.hpp"

#include "algorithms/text.hpp"

namespace validation {

bool isLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int daysInMonth(int y, int m) {
  static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  return (m == 2 && isLeapYear(y)) ? 29 : days[m - 1];
}

std::optional<Date> parseDate(const std::string& s) {
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return std::nullopt;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (i == 4 || i == 7) continue;
    if (s[i] < '0' || s[i] > '9') return std::nullopt;
  }
  Date d;
  d.year = std::stoi(s.substr(0, 4));
  d.month = std::stoi(s.substr(5, 2));
  d.day = std::stoi(s.substr(8, 2));
  if (d.year < 1900 || d.year > 2200) return std::nullopt;
  if (d.month < 1 || d.month > 12 || d.day < 1 || d.day > daysInMonth(d.year, d.month)) return std::nullopt;
  return d;
}

std::string formatDate(const Date& d) {
  auto two = [](int v) { return std::string(v < 10 ? "0" : "") + std::to_string(v); };
  return std::to_string(d.year) + "-" + two(d.month) + "-" + two(d.day);
}

// Howard Hinnant's public-domain civil calendar algorithms.
long long toDayNumber(const Date& date) {
  int y = date.year;
  const unsigned m = static_cast<unsigned>(date.month), d = static_cast<unsigned>(date.day);
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long long>(doe) - 719468;
}

Date fromDayNumber(long long z) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long long y = static_cast<long long>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  return Date{static_cast<int>(y + (m <= 2)), static_cast<int>(m), static_cast<int>(d)};
}

Date addDays(const Date& d, long long days) { return fromDayNumber(toDayNumber(d) + days); }

Date addMonths(const Date& d, int months) {
  const int total = d.year * 12 + (d.month - 1) + months;
  Date r;
  r.year = total / 12;
  r.month = total % 12 + 1;
  const int last = daysInMonth(r.year, r.month);
  r.day = d.day > last ? last : d.day;
  return r;
}

int compareDates(const Date& a, const Date& b) {
  if (a.year != b.year) return a.year < b.year ? -1 : 1;
  if (a.month != b.month) return a.month < b.month ? -1 : 1;
  if (a.day != b.day) return a.day < b.day ? -1 : 1;
  return 0;
}

std::string toLowerAscii(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
  return s;
}

std::string toUpperAscii(std::string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
  return s;
}

std::string trim(const std::string& s) {
  std::size_t b = 0, e = s.size();
  while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
  while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
  return s.substr(b, e - b);
}

static bool isAlnum(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }

bool isValidEmail(const std::string& email) {
  if (email.size() < 6 || email.size() > 150) return false;
  const std::size_t at = email.find('@');
  if (at == std::string::npos || at != email.rfind('@') || at == 0 || at > 64) return false;
  const std::string local = email.substr(0, at), domain = email.substr(at + 1);
  for (char c : local)
    if (!(isAlnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-')) return false;
  if (local.front() == '.' || local.back() == '.' || local.find("..") != std::string::npos) return false;
  if (domain.size() < 4 || domain.find('.') == std::string::npos) return false;
  if (domain.front() == '.' || domain.back() == '.' || domain.front() == '-' || domain.back() == '-') return false;
  if (domain.find("..") != std::string::npos) return false;
  for (char c : domain)
    if (!(isAlnum(c) || c == '.' || c == '-')) return false;
  const std::string tld = domain.substr(domain.rfind('.') + 1);
  if (tld.size() < 2) return false;
  for (char c : tld)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
  return true;
}

bool isValidPassword(const std::string& p) {
  if (p.size() < 8 || p.size() > 128) return false;
  bool letter = false, digit = false;
  for (unsigned char c : p) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80) letter = true;
    if (c >= '0' && c <= '9') digit = true;
  }
  return letter && digit;
}

bool isValidPersonName(const std::string& utf8) {
  const std::string t = trim(utf8);
  const auto cps = algo::text::decodeUtf8(t);
  if (cps.size() < 2 || cps.size() > 120) return false;
  for (char32_t cp : cps)
    if (cp < 0x20 || cp == 0x7F || cp == 0xFFFD) return false;
  return true;
}

bool isValidLabel(const std::string& utf8, std::size_t minChars, std::size_t maxChars) {
  const auto cps = algo::text::decodeUtf8(trim(utf8));
  if (cps.size() < minChars || cps.size() > maxChars) return false;
  for (char32_t cp : cps)
    if (cp < 0x20 || cp == 0x7F || cp == 0xFFFD) return false;
  return true;
}

bool isValidPassport(const std::string& p) {
  if (p.size() < 6 || p.size() > 12) return false;
  for (char c : p)
    if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
  return true;
}

bool isValidPhone(const std::string& p) {
  if (p.size() < 6 || p.size() > 20) return false;
  int digits = 0;
  for (char c : p) {
    if (c >= '0' && c <= '9') ++digits;
    else if (!(c == '+' || c == '-' || c == ' ' || c == '(' || c == ')')) return false;
  }
  return digits >= 6;
}

}  // namespace validation
