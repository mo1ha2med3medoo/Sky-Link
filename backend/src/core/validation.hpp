#pragma once
// Input validation shared by all services, plus calendar-date helpers (no time zones involved:
// "today" always comes from the database server).
#include <optional>
#include <string>
#include <vector>

namespace validation {

struct FieldError {
  std::string field;
  std::string message;
};

class Validator {
 public:
  void add(const std::string& field, const std::string& message) { errors_.push_back({field, message}); }
  bool ok() const { return errors_.empty(); }
  const std::vector<FieldError>& errors() const { return errors_; }

 private:
  std::vector<FieldError> errors_;
};

struct Date {
  int year = 0, month = 0, day = 0;
};

bool isLeapYear(int y);
int daysInMonth(int y, int m);
std::optional<Date> parseDate(const std::string& iso);  // strict YYYY-MM-DD, real calendar dates only
std::string formatDate(const Date& d);
long long toDayNumber(const Date& d);                   // days since 1970-01-01
Date fromDayNumber(long long days);
Date addDays(const Date& d, long long days);
Date addMonths(const Date& d, int months);              // clamps the day (Aug 31 + 6 months = Feb 28/29)
int compareDates(const Date& a, const Date& b);         // -1, 0, 1

bool isValidEmail(const std::string& email);
bool isValidPassword(const std::string& password);      // 8-128 chars, at least one letter and one digit
bool isValidPersonName(const std::string& utf8);        // 2-120 characters, no control characters
bool isValidPassport(const std::string& passport);      // 6-12 characters A-Z / 0-9 (upper case)
bool isValidPhone(const std::string& phone);
bool isValidLabel(const std::string& utf8, std::size_t minChars, std::size_t maxChars);  // names of countries, centers...            // 6-20 characters: digits, + - ( ) and spaces
std::string toLowerAscii(std::string s);
std::string toUpperAscii(std::string s);
std::string trim(const std::string& s);

}  // namespace validation
