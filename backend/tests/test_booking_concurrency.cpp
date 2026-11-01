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
#include "db/pool.hpp"
#include "db/query.hpp"
#include "services/booking_service.hpp"

namespace {

std::string connectionString() {
  return envOr("DB_CONNECTION_STRING",
               "Driver={ODBC Driver 18 for SQL Server};Server=localhost\\SQLEXPRESS01;Database=VisaBooking;"
               "Trusted_Connection=Yes;TrustServerCertificate=Yes;");
}

struct Fixture {
  std::unique_ptr<db::ConnectionPool> pool;
  int visaId = 0, visaTypeId = 0, centerId = 0, userA = 0, userB = 0;
  std::vector<int> slots;

  bool init(std::string& reason) {
    try {
      pool = std::make_unique<db::ConnectionPool>(connectionString(), 4, 10);
      auto lease = pool->acquire();
      nanodbc::connection& c = lease.conn();
      {
        auto r = db::Query(c, "SELECT TOP 1 v.VisaId, v.VisaTypeId FROM dbo.Visas v JOIN dbo.VisaTypes t "
                              "ON t.VisaTypeId = v.VisaTypeId WHERE t.Code = 'TOURIST' ORDER BY v.VisaId").run();
        if (!r.next()) { reason = "no demo data (run reset-demo.ps1)"; return false; }
        visaId = db::num(r, 0);
        visaTypeId = db::num(r, 1);
      }
      {
        auto r = db::Query(c, "SELECT TOP 1 CenterId FROM dbo.Centers ORDER BY CenterId").run();
        if (!r.next()) { reason = "no centers"; return false; }
        centerId = db::num(r, 0);
      }
      {
        auto r = db::Query(c, "SELECT TOP 2 UserId FROM dbo.Users WHERE Role = 'User' ORDER BY UserId").run();
        if (!r.next()) { reason = "no users"; return false; }
        userA = db::num(r, 0);
        if (!r.next()) { reason = "need two users"; return false; }
        userB = db::num(r, 0);
      }
      return true;
    } catch (const std::exception& e) {
      reason = e.what();
      return false;
    }
  }

  // A temporary slot about a year ahead; `offsetDays` keeps the slots of one test apart.
  int makeSlot(int offsetDays, int capacity) {
    auto lease = pool->acquire();
    auto r = db::Query(lease.conn(),
                       "INSERT INTO dbo.Slots (CenterId, VisaTypeId, SlotDate, SlotTime, Capacity, BookedCount) "
                       "OUTPUT INSERTED.SlotId VALUES (?, ?, DATEADD(DAY, " + std::to_string(offsetDays) +
                       ", CAST(GETDATE() AS DATE)), '09:00', ?, 0)").i(centerId).i(visaTypeId).i(capacity).run();
    r.next();
    const int id = r.get<int>(0);
    slots.push_back(id);
    return id;
  }

  int bookedCount(int slotId) {
    auto lease = pool->acquire();
    auto r = db::Query(lease.conn(), "SELECT BookedCount FROM dbo.Slots WHERE SlotId = ?").i(slotId).run();
    r.next();
    return db::num(r, 0);
  }

  ~Fixture() {
    if (!pool) return;
    try {
      auto lease = pool->acquire();
      for (int s : slots) {
        db::Query(lease.conn(), "DELETE h FROM dbo.StatusHistory h JOIN dbo.Bookings b ON b.BookingId = h.BookingId WHERE b.SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE a FROM dbo.Applicants a JOIN dbo.Bookings b ON b.BookingId = a.BookingId WHERE b.SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE FROM dbo.Bookings WHERE SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE FROM dbo.Slots WHERE SlotId = ?").i(s).run();
      }
    } catch (...) {
    }
  }
};

CreateBookingInput makeInput(int visaId, int slotId) {
  CreateBookingInput in;
  in.visaId = visaId;
  in.slotId = slotId;
  in.applicant.fullName = "Test Applicant";
  in.applicant.passportNumber = "TEST12345";
  in.applicant.nationality = "Egyptian";
  in.applicant.dateOfBirth = "1990-05-17";
  in.applicant.passportExpiry = "2045-01-01";
  return in;
}

}  // namespace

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
