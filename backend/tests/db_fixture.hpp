#pragma once
// Shared set-up for the tests that talk to the real VisaBooking database (run database/reset-demo.ps1 first).
// Every test creates its own temporary slots about a year ahead and the fixture deletes everything it created.
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/config.hpp"
#include "db/pool.hpp"
#include "db/query.hpp"
#include "services/booking_service.hpp"

namespace dbtest {

inline std::string connectionString() {
  return envOr("DB_CONNECTION_STRING",
               "Driver={ODBC Driver 18 for SQL Server};Server=localhost\\SQLEXPRESS01;Database=VisaBooking;"
               "Trusted_Connection=Yes;TrustServerCertificate=Yes;");
}

struct Fixture {
  std::unique_ptr<db::ConnectionPool> pool;
  int visaId = 0, visaTypeId = 0, centerId = 0, userA = 0, userB = 0, adminId = 0;
  std::string startedAt;  // database time when the test started (used to remove the e-mails it caused)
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
      {
        auto r = db::Query(c, "SELECT TOP 1 UserId FROM dbo.Users WHERE Role = 'Admin' ORDER BY UserId").run();
        if (!r.next()) { reason = "no admin user"; return false; }
        adminId = db::num(r, 0);
      }
      {
        auto r = db::Query(c, "SELECT CONVERT(VARCHAR(23), SYSUTCDATETIME(), 126)").run();
        r.next();
        startedAt = db::str(r, 0);
      }
      return true;
    } catch (const std::exception& e) {
      reason = e.what();
      return false;
    }
  }

  // One number from a query written by the test itself (only integers are ever put into the text).
  int scalar(const std::string& sql) {
    auto lease = pool->acquire();
    auto r = db::Query(lease.conn(), sql).run();
    return r.next() ? db::num(r, 0) : 0;
  }
  std::string scalarText(const std::string& sql) {
    auto lease = pool->acquire();
    auto r = db::Query(lease.conn(), sql).run();
    return r.next() ? db::str(r, 0) : std::string();
  }

  // A temporary slot about a year ahead; `offsetDays` keeps the slots of one test apart.
  int makeSlot(int offsetDays, int capacity, const std::string& time = "09:00") {  // `time` is fixed text from the test
    auto lease = pool->acquire();
    auto r = db::Query(lease.conn(),
                       "INSERT INTO dbo.Slots (CenterId, VisaTypeId, SlotDate, SlotTime, Capacity, BookedCount) "
                       "OUTPUT INSERTED.SlotId VALUES (?, ?, DATEADD(DAY, " + std::to_string(offsetDays) +
                       ", CAST(GETDATE() AS DATE)), '" + time + "', ?, 0)").i(centerId).i(visaTypeId).i(capacity).run();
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
        db::Query(lease.conn(), "DELETE n FROM dbo.Notifications n JOIN dbo.Bookings b ON b.BookingId = n.BookingId WHERE b.SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE p FROM dbo.Payments p JOIN dbo.Bookings b ON b.BookingId = p.BookingId WHERE b.SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE h FROM dbo.StatusHistory h JOIN dbo.Bookings b ON b.BookingId = h.BookingId WHERE b.SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE a FROM dbo.Applicants a JOIN dbo.Bookings b ON b.BookingId = a.BookingId WHERE b.SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE FROM dbo.Bookings WHERE SlotId = ?").i(s).run();
        db::Query(lease.conn(), "DELETE FROM dbo.Slots WHERE SlotId = ?").i(s).run();
      }
      if (!startedAt.empty()) {  // startedAt comes from the database (digits, dashes, colons), never from a user
        db::Query(lease.conn(), "DELETE FROM dbo.EmailOutbox WHERE CreatedAt >= CAST('" + startedAt + "' AS DATETIME2)").run();
        db::Query(lease.conn(), "DELETE FROM dbo.AuditLog WHERE CreatedAt >= CAST('" + startedAt + "' AS DATETIME2)").run();
      }
    } catch (...) {
    }
  }
};

inline CreateBookingInput makeInput(int visaId, int slotId) {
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

}  // namespace dbtest
