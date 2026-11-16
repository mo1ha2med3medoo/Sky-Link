#pragma once
// Plans the appointment slots an admin asks to create in bulk: every date from..to, except the
// skipped weekdays, at each of the given times. Pure logic (no database).
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/validation.hpp"

namespace slotgen {

struct Slot {
  std::string date;  // YYYY-MM-DD
  std::string time;  // HH:MM
};

constexpr int kMaxDays = 120;
constexpr std::size_t kMaxSlots = 2000;

// 0 = Sunday ... 6 = Saturday
inline int weekday(const validation::Date& d) {
  const long long n = validation::toDayNumber(d);  // 1970-01-01 was a Thursday (4)
  return static_cast<int>(((n % 7) + 7 + 4) % 7);
}

inline bool isValidTime(const std::string& t) {
  if (t.size() != 5 || t[2] != ':') return false;
  for (int i : {0, 1, 3, 4})
    if (t[i] < '0' || t[i] > '9') return false;
  const int h = (t[0] - '0') * 10 + (t[1] - '0'), m = (t[3] - '0') * 10 + (t[4] - '0');
  return h <= 23 && m <= 59;
}

// Returns the slots in date order (times in the order given), or an error text.
inline std::pair<std::vector<Slot>, std::string> plan(const std::string& from, const std::string& to,
                                                      const std::vector<std::string>& times,
                                                      const std::vector<int>& skipWeekdays) {
  using namespace validation;
  const auto a = parseDate(from), b = parseDate(to);
  if (!a || !b) return {{}, "from and to must be dates (YYYY-MM-DD)"};
  if (compareDates(*a, *b) > 0) return {{}, "from must not be after to"};
  const long long days = toDayNumber(*b) - toDayNumber(*a) + 1;
  if (days > kMaxDays) return {{}, "the date range is limited to " + std::to_string(kMaxDays) + " days"};
  if (times.empty() || times.size() > 8) return {{}, "give between 1 and 8 times (HH:MM)"};
  for (const auto& t : times)
    if (!isValidTime(t)) return {{}, "times must look like HH:MM"};
  for (int w : skipWeekdays)
    if (w < 0 || w > 6) return {{}, "weekdays are numbers from 0 (Sunday) to 6 (Saturday)"};

  std::vector<Slot> out;
  for (long long i = 0; i < days; ++i) {
    const Date d = addDays(*a, i);
    bool skip = false;
    for (int w : skipWeekdays) skip = skip || w == weekday(d);
    if (skip) continue;
    for (const auto& t : times) {
      out.push_back({formatDate(d), t});
      if (out.size() > kMaxSlots) return {{}, "that would create more than " + std::to_string(kMaxSlots) + " slots"};
    }
  }
  return {out, ""};
}

}  // namespace slotgen
