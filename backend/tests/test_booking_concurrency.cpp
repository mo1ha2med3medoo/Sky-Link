// Integration tests against the real VisaBooking database (run database/reset-demo.ps1 first).
// They create their own temporary slots far in the future and delete everything afterwards.
// If the database is not reachable the tests are skipped.
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "core/api_error.hpp"
#include "core/config.hpp"
#include "db_fixture.hpp"
#include "services/booking_service.hpp"


using dbtest::Fixture;
using dbtest::makeInput;


TEST(BookingConcurrency, TwoBookingsForTheLastSlotExactlyOneWins) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService service(*fx.pool);
  const int slot = fx.makeSlot(330, 1);  // capacity 1

  std::atomic<bool> go{false};
  std::atomic<int> successes{0}, full{0}, other{0};
  auto worker = [&](int userId) {
    while (!go.load()) std::this_thread::yield();
    try {
      service.create(userId, makeInput(fx.visaId, slot));
      ++successes;
    } catch (const ApiError& e) {
      if (e.code() == "SLOT_FULL") ++full;
      else ++other;
    } catch (...) {
      ++other;
    }
  };
  std::thread a(worker, fx.userA), b(worker, fx.userB);
  go = true;
  a.join();
  b.join();

  EXPECT_EQ(successes.load(), 1);
  EXPECT_EQ(full.load(), 1);
  EXPECT_EQ(other.load(), 0);
  EXPECT_EQ(fx.bookedCount(slot), 1);
}

TEST(BookingConcurrency, ManyThreadsNeverExceedCapacity) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService service(*fx.pool);
  const int slot = fx.makeSlot(331, 3);  // capacity 3, eight competing requests

  std::atomic<bool> go{false};
  std::atomic<int> successes{0}, full{0}, other{0};
  std::vector<std::thread> threads;
  for (int i = 0; i < 8; ++i)
    threads.emplace_back([&, i] {
      while (!go.load()) std::this_thread::yield();
      try {
        service.create(i % 2 == 0 ? fx.userA : fx.userB, makeInput(fx.visaId, slot));
        ++successes;
      } catch (const ApiError& e) {
        if (e.code() == "SLOT_FULL") ++full;
        else ++other;
      } catch (...) {
        ++other;
      }
    });
  go = true;
  for (auto& t : threads) t.join();

  EXPECT_EQ(successes.load(), 3);
  EXPECT_EQ(full.load(), 5);
  EXPECT_EQ(other.load(), 0);
  EXPECT_EQ(fx.bookedCount(slot), 3);
}

TEST(BookingFlow, CancelFreesTheSlotAndOnlyTheOwnerMayCancel) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService service(*fx.pool);
  const int slot = fx.makeSlot(332, 2);

  const nlohmann::json created = service.create(fx.userA, makeInput(fx.visaId, slot));
  const int bookingId = created["id"].get<int>();
  EXPECT_EQ(created["status"].get<std::string>(), "PaymentPending");
  EXPECT_EQ(fx.bookedCount(slot), 1);

  bool otherUserGot404 = false;
  try {
    service.cancel(bookingId, fx.userB, "User");
  } catch (const ApiError& e) {
    otherUserGot404 = e.status() == 404;
  }
  EXPECT_TRUE(otherUserGot404);
  EXPECT_EQ(fx.bookedCount(slot), 1);

  const nlohmann::json cancelled = service.cancel(bookingId, fx.userA, "User");
  EXPECT_EQ(cancelled["status"].get<std::string>(), "Cancelled");
  EXPECT_EQ(fx.bookedCount(slot), 0);

  bool secondCancelRejected = false;
  try {
    service.cancel(bookingId, fx.userA, "User");
  } catch (const ApiError& e) {
    secondCancelRejected = e.status() == 409;
  }
  EXPECT_TRUE(secondCancelRejected);
}

TEST(BookingFlow, RescheduleMovesTheBookingBetweenSlots) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService service(*fx.pool);
  const int slotA = fx.makeSlot(333, 2);
  const int slotB = fx.makeSlot(334, 1);

  const int bookingId = service.create(fx.userA, makeInput(fx.visaId, slotA))["id"].get<int>();
  const nlohmann::json moved = service.reschedule(bookingId, fx.userA, "User", slotB);
  EXPECT_EQ(moved["appointment"]["slotId"].get<int>(), slotB);
  EXPECT_EQ(fx.bookedCount(slotA), 0);
  EXPECT_EQ(fx.bookedCount(slotB), 1);

  bool fullRejected = false;  // slotB now has capacity 1 and is taken
  const int other = service.create(fx.userB, makeInput(fx.visaId, slotA))["id"].get<int>();
  try {
    service.reschedule(other, fx.userB, "User", slotB);
  } catch (const ApiError& e) {
    fullRejected = e.code() == "SLOT_FULL";
  }
  EXPECT_TRUE(fullRejected);
}

TEST(BookingFlow, RejectsBadInputBeforeTouchingTheDatabase) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService service(*fx.pool);
  nlohmann::json body = nlohmann::json::object();
  body["visaId"] = 1;
  body["slotId"] = 1;
  nlohmann::json applicant = nlohmann::json::object();
  applicant["fullName"] = "A";
  applicant["passportNumber"] = "bad";
  body["applicant"] = applicant;
  bool rejected = false;
  try {
    service.parseCreate(body);
  } catch (const ApiError& e) {
    rejected = e.status() == 400 && e.code() == "VALIDATION_ERROR";
  }
  EXPECT_TRUE(rejected);
}
