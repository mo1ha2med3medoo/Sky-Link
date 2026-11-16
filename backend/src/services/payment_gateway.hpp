#pragma once
// A pretend payment gateway for the prototype. Nothing is charged and nothing leaves the server.
// Any Luhn-valid card is approved, except these test cards (the same idea as real gateways' test numbers):
//   4000 0000 0000 0002  -> CARD_DECLINED
//   4000 0000 0000 9995  -> INSUFFICIENT_FUNDS
//   4000 0000 0000 0069  -> CARD_EXPIRED
//   4000 0000 0000 0127  -> INCORRECT_CVC
// A card whose expiry month is already over is declined with CARD_EXPIRED.
#include <optional>
#include <string>

namespace gateway {

struct Result {
  bool approved = false;
  std::string reason;  // empty when approved, otherwise one of the codes above
};

struct Expiry {
  int month = 0;
  int year = 0;  // four digits
};

// Removes spaces and dashes. Returns "" if anything else than digits remains.
inline std::string normalizeCardNumber(const std::string& input) {
  std::string out;
  for (char c : input) {
    if (c == ' ' || c == '-') continue;
    if (c < '0' || c > '9') return "";
    out.push_back(c);
  }
  return out;
}

inline bool luhnValid(const std::string& digits) {
  if (digits.size() < 13 || digits.size() > 19) return false;
  int sum = 0;
  bool dbl = false;
  for (std::size_t i = digits.size(); i-- > 0;) {
    int d = digits[i] - '0';
    if (dbl) {
      d *= 2;
      if (d > 9) d -= 9;
    }
    sum += d;
    dbl = !dbl;
  }
  return sum % 10 == 0;
}

// "MM/YY" or "MM/YYYY".
inline std::optional<Expiry> parseExpiry(const std::string& text) {
  const std::size_t slash = text.find('/');
  if (slash == std::string::npos) return std::nullopt;
  const std::string m = text.substr(0, slash), y = text.substr(slash + 1);
  if (m.size() != 2 || (y.size() != 2 && y.size() != 4)) return std::nullopt;
  for (char c : m + y)
    if (c < '0' || c > '9') return std::nullopt;
  Expiry e;
  e.month = std::stoi(m);
  e.year = std::stoi(y);
  if (y.size() == 2) e.year += 2000;
  if (e.month < 1 || e.month > 12) return std::nullopt;
  return e;
}

inline bool isCvc(const std::string& cvc) {
  if (cvc.size() < 3 || cvc.size() > 4) return false;
  for (char c : cvc)
    if (c < '0' || c > '9') return false;
  return true;
}

inline bool endsWith(const std::string& s, const std::string& suffix) {
  return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline Result charge(const std::string& digits, const Expiry& expiry, const std::string& /*cvc*/, int currentYear,
                     int currentMonth) {
  Result r;
  const bool expired = expiry.year < currentYear || (expiry.year == currentYear && expiry.month < currentMonth);
  if (expired) {
    r.reason = "CARD_EXPIRED";
  } else if (digits == "4000000000000002") {
    r.reason = "CARD_DECLINED";
  } else if (digits == "4000000000009995") {
    r.reason = "INSUFFICIENT_FUNDS";
  } else if (digits == "4000000000000069") {
    r.reason = "CARD_EXPIRED";
  } else if (digits == "4000000000000127") {
    r.reason = "INCORRECT_CVC";
  } else {
    r.approved = true;
  }
  return r;
}

}  // namespace gateway
