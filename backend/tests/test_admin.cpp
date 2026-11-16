#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "services/admin_bookings.hpp"
#include "services/csv.hpp"
#include "services/slot_generator.hpp"

// ---------------------------------------------------------------- CSV
TEST(Csv, QuotesCommasQuotesAndNewlines) {
  EXPECT_EQ(csv::field("plain"), "plain");
  EXPECT_EQ(csv::field("a,b"), "\"a,b\"");
  EXPECT_EQ(csv::field("say \"hi\""), "\"say \"\"hi\"\"\"");
  EXPECT_EQ(csv::field("two\nlines"), "\"two\nlines\"");
  EXPECT_EQ(csv::field(""), "");
  EXPECT_EQ(csv::field("محمد وليد"), "محمد وليد");
}

TEST(Csv, FormulaInjectionIsNeutralised) {
  EXPECT_EQ(csv::field("=SUM(A1:A9)"), "'=SUM(A1:A9)");
  EXPECT_EQ(csv::field("+cmd|' /C calc'!A0"), "'+cmd|' /C calc'!A0");
  EXPECT_EQ(csv::field("@SUM(1)"), "'@SUM(1)");
  EXPECT_EQ(csv::field("-1+1"), "'-1+1");
  EXPECT_EQ(csv::field("\t=1"), "'\t=1");
  EXPECT_EQ(csv::field("-5"), "-5");        // real numbers stay numbers
  EXPECT_EQ(csv::field("-12.50"), "-12.50");
  EXPECT_EQ(csv::field("42.00"), "42.00");
  EXPECT_NE(csv::field("+cmd").front(), '+');
}

TEST(Csv, LineJoinsCellsWithCrlf) {
  EXPECT_EQ(csv::line({"a", "b,c", "=x"}), "a,\"b,c\",'=x\r\n");
  EXPECT_EQ(csv::line({}), "\r\n");
}

// ---------------------------------------------------------------- slot generator
TEST(SlotGenerator, WeekdayMatchesTheCalendar) {
  EXPECT_EQ(slotgen::weekday(*validation::parseDate("1970-01-01")), 4);  // Thursday
  EXPECT_EQ(slotgen::weekday(*validation::parseDate("2026-11-01")), 0);  // Sunday
  EXPECT_EQ(slotgen::weekday(*validation::parseDate("2026-11-06")), 5);  // Friday
  EXPECT_EQ(slotgen::weekday(*validation::parseDate("2026-11-07")), 6);  // Saturday
  EXPECT_EQ(slotgen::weekday(*validation::parseDate("2024-02-29")), 4);  // Thursday (leap day)
}

TEST(SlotGenerator, SkipsFridaysAndSaturdays) {
  auto r = slotgen::plan("2026-11-01", "2026-11-14", {"09:00", "11:00"}, {5, 6});  // two weeks, Sun-Thu only
  ASSERT_TRUE(r.second.empty());
  EXPECT_EQ(r.first.size(), static_cast<std::size_t>(20));  // 10 working days x 2 times
  std::set<std::string> dates;
  for (const auto& s : r.first) dates.insert(s.date);
  EXPECT_EQ(dates.count("2026-11-06"), static_cast<std::size_t>(0));
  EXPECT_EQ(dates.count("2026-11-07"), static_cast<std::size_t>(0));
  EXPECT_EQ(dates.count("2026-11-05"), static_cast<std::size_t>(1));
  EXPECT_EQ(r.first.front().date, "2026-11-01");
  EXPECT_EQ(r.first.front().time, "09:00");
  EXPECT_EQ(r.first[1].time, "11:00");
}

TEST(SlotGenerator, SingleDayAndNoSkips) {
  auto r = slotgen::plan("2026-12-25", "2026-12-25", {"08:30"}, {});
  ASSERT_EQ(r.first.size(), static_cast<std::size_t>(1));
  EXPECT_EQ(r.first[0].date, "2026-12-25");
}

TEST(SlotGenerator, RejectsBadInput) {
  EXPECT_FALSE(slotgen::plan("2026-13-01", "2026-12-01", {"09:00"}, {}).second.empty());
  EXPECT_FALSE(slotgen::plan("2026-12-05", "2026-12-01", {"09:00"}, {}).second.empty());      // from after to
  EXPECT_FALSE(slotgen::plan("2026-01-01", "2026-12-31", {"09:00"}, {}).second.empty());      // longer than 120 days
  EXPECT_FALSE(slotgen::plan("2026-12-01", "2026-12-02", {}, {}).second.empty());             // no times
  EXPECT_FALSE(slotgen::plan("2026-12-01", "2026-12-02", {"9:00"}, {}).second.empty());       // bad time format
  EXPECT_FALSE(slotgen::plan("2026-12-01", "2026-12-02", {"24:00"}, {}).second.empty());
  EXPECT_FALSE(slotgen::plan("2026-12-01", "2026-12-02", {"09:60"}, {}).second.empty());
  EXPECT_FALSE(slotgen::plan("2026-12-01", "2026-12-02", {"09:00"}, {7}).second.empty());     // weekday out of range
  std::vector<std::string> nine(9, "09:00");
  EXPECT_FALSE(slotgen::plan("2026-12-01", "2026-12-02", nine, {}).second.empty());           // more than 8 times
}

TEST(SlotGenerator, StopsAtTheSlotLimit) {
  std::vector<std::string> eight = {"08:00", "09:00", "10:00", "11:00", "12:00", "13:00", "14:00", "15:00"};
  auto r = slotgen::plan("2026-01-01", "2026-04-30", eight, {});  // 120 days x 8 = 960: fine
  EXPECT_TRUE(r.second.empty());
  EXPECT_EQ(r.first.size(), static_cast<std::size_t>(960));
}

// ---------------------------------------------------------------- admin applications table
namespace {
std::vector<AdminBookingRow> sampleRows() {
  auto mk = [](int id, const char* ref, const char* status, double fee, const char* applicant, const char* email, const char* passport,
               const char* created, const char* date, const char* country) {
    AdminBookingRow r;
    r.id = id;
    r.reference = ref;
    r.status = status;
    r.fee = fee;
    r.applicantName = applicant;
    r.userEmail = email;
    r.passport = passport;
    r.createdAt = created;
    r.appointmentDate = date;
    r.appointmentTime = "09:00";
    r.countryNameEn = country;
    return r;
  };
  return {
      mk(1, "VB-AAAA1111", "Paid", 60, "Ahmed Hassan", "user1@visa-demo.example", "A12345678", "2026-10-30T10:00:00", "2026-11-05", "Turkey"),
      mk(2, "VB-BBBB2222", "PaymentPending", 90, "Sara Mahmoud", "user2@visa-demo.example", "B22222222", "2026-10-31T09:00:00", "2026-11-03", "Japan"),
      mk(3, "VB-CCCC3333", "Paid", 30, "Omar Khaled", "user3@visa-demo.example", "C33333333", "2026-10-29T08:00:00", "2026-11-10", "France"),
      mk(4, "VB-AAAA4444", "Cancelled", 60, "أحمد حسن", "user1@visa-demo.example", "A44444444", "2026-10-28T12:00:00", "2026-11-01", "Turkey"),
  };
}
std::vector<int> ids(const std::vector<AdminBookingRow>& rows) {
  std::vector<int> out;
  for (const auto& r : rows) out.push_back(r.id);
  return out;
}
}  // namespace

TEST(AdminBookings, DefaultIsNewestFirst) {
  EXPECT_EQ(ids(selectBookings(sampleRows(), BookingQuery{})), (std::vector<int>{2, 1, 3, 4}));
}

TEST(AdminBookings, FilterByStatus) {
  BookingQuery q;
  q.status = "Paid";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{1, 3}));
  q.status = "Approved";
  EXPECT_TRUE(selectBookings(sampleRows(), q).empty());
}

TEST(AdminBookings, SearchByReferenceNameEmailAndPassport) {
  BookingQuery q;
  q.sortBy = "reference";
  q.order = "asc";
  q.q = "vb-aaaa";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{1, 4}));    // reference prefix, any case
  q.q = "sara";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{2}));       // first name
  q.q = "hassan";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{1}));       // a word inside the name
  q.q = "user3@";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{3}));       // e-mail
  q.q = "c3333";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{3}));       // passport
  q.q = "احمد";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{4}));       // Arabic, with or without the hamza
  q.q = "nobody";
  EXPECT_TRUE(selectBookings(sampleRows(), q).empty());
}

TEST(AdminBookings, SearchAndStatusCombine) {
  BookingQuery q;
  q.q = "user1@";
  q.status = "Paid";
  EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{1}));
}

TEST(AdminBookings, SortKeysAndBothAlgorithms) {
  for (const char* algorithm : {"merge", "quick"}) {
    BookingQuery q;
    q.algorithm = algorithm;
    q.sortBy = "fee";
    q.order = "asc";
    EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{3, 1, 4, 2})) << algorithm;   // ties (60) keep id order
    q.order = "desc";
    EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{2, 1, 4, 3})) << algorithm;
    q.sortBy = "appointmentDate";
    q.order = "asc";
    EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{4, 2, 1, 3})) << algorithm;
    q.sortBy = "country";
    EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{3, 2, 1, 4})) << algorithm;   // France, Japan, Turkey, Turkey
    q.sortBy = "status";
    EXPECT_EQ(ids(selectBookings(sampleRows(), q)), (std::vector<int>{4, 1, 3, 2})) << algorithm;   // Cancelled, Paid, Paid, PaymentPending
  }
}

TEST(AdminBookings, ValidSortKeys) {
  for (const char* k : {"createdAt", "appointmentDate", "status", "fee", "reference", "applicant", "country"}) EXPECT_TRUE(validSortKey(k)) << k;
  EXPECT_FALSE(validSortKey("password"));
  EXPECT_FALSE(validSortKey(""));
}
