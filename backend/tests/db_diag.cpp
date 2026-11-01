// Diagnostic: which SQL statement shapes work with bound parameters on this machine?
// Everything that writes runs inside a transaction that is rolled back, so no data changes.
#include <functional>
#include <iostream>
#include <string>

#include <nanodbc/nanodbc.h>

#include "core/config.hpp"
#include "repositories/repositories.hpp"

static int g_failures = 0;

static void check(const std::string& name, const std::function<void()>& fn) {
  try {
    fn();
    std::cout << "[ PASS ] " << name << "\n";
  } catch (const std::exception& e) {
    ++g_failures;
    std::cout << "[ FAIL ] " << name << "\n         " << e.what() << "\n";
  }
}

int main() {
  const std::string cs = envOr("DB_CONNECTION_STRING",
                               "Driver={ODBC Driver 18 for SQL Server};Server=localhost\\SQLEXPRESS01;"
                               "Database=VisaBooking;Trusted_Connection=Yes;TrustServerCertificate=Yes;");
  nanodbc::connection conn;
  try {
    conn = nanodbc::connection(cs, 10);
  } catch (const std::exception& e) {
    std::cout << "Cannot connect: " << e.what() << "\n";
    return 2;
  }

  int centerId = 0, typeId = 0, userId = 0, slotId = 0;
  std::string email;
  try {
    auto r = nanodbc::execute(
        conn,
        "SELECT TOP 1 c.CenterId, t.VisaTypeId, (SELECT TOP 1 UserId FROM dbo.Users ORDER BY UserId), "
        "(SELECT TOP 1 SlotId FROM dbo.Slots ORDER BY SlotId), (SELECT TOP 1 Email FROM dbo.Users ORDER BY UserId) "
        "FROM dbo.Centers c, dbo.VisaTypes t ORDER BY c.CenterId, t.VisaTypeId");
    if (!r.next()) throw std::runtime_error("no data: run database\\reset-demo.ps1 first");
    centerId = r.get<int>(0);
    typeId = r.get<int>(1);
    userId = r.get<int>(2);
    slotId = r.get<int>(3);
    email = r.get<std::string>(4);
  } catch (const std::exception& e) {
    std::cout << "Setup query failed: " << e.what() << "\n";
    return 2;
  }
  std::cout << "Using centerId=" << centerId << " visaTypeId=" << typeId << " userId=" << userId << " slotId=" << slotId << "\n\n";

  check("A  SELECT ... WHERE UserId = ?            (int parameter)", [&] {
    nanodbc::statement st(conn, "SELECT UserId FROM dbo.Users WHERE UserId = ?");
    st.bind(0, &userId);
    auto r = nanodbc::execute(st);
    if (!r.next()) throw std::runtime_error("no row returned");
  });

  check("B  SELECT ... WHERE Email = ?             (text parameter)", [&] {
    nanodbc::statement st(conn, "SELECT UserId FROM dbo.Users WHERE Email = ?");
    st.bind(0, email.c_str());
    auto r = nanodbc::execute(st);
    if (!r.next()) throw std::runtime_error("no row returned");
  });

  check("C  UPDATE ... WHERE SlotId = ?            (int parameter, no result set)", [&] {
    nanodbc::statement st(conn, "UPDATE dbo.Slots SET BookedCount = BookedCount WHERE SlotId = ?");
    st.bind(0, &slotId);
    nanodbc::execute(st);
  });

  const char* insertValues =
      "INSERT INTO dbo.Slots (CenterId, VisaTypeId, SlotDate, SlotTime, Capacity, BookedCount) ";
  int capacity = 2;

  check("D  INSERT ... OUTPUT INSERTED.SlotId VALUES (?, ?, ..., ?, 0)", [&] {
    nanodbc::transaction txn(conn);
    nanodbc::statement st(conn, std::string(insertValues) +
                                    "OUTPUT INSERTED.SlotId VALUES (?, ?, DATEADD(DAY, 400, CAST(GETDATE() AS DATE)), '09:00', ?, 0)");
    st.bind(0, &centerId);
    st.bind(1, &typeId);
    st.bind(2, &capacity);
    auto r = nanodbc::execute(st);
    if (!r.next()) throw std::runtime_error("no id returned");
    (void)r.get<int>(0);
  });

  check("E  INSERT without OUTPUT, same parameters", [&] {
    nanodbc::transaction txn(conn);
    nanodbc::statement st(conn, std::string(insertValues) +
                                    "VALUES (?, ?, DATEADD(DAY, 401, CAST(GETDATE() AS DATE)), '09:00', ?, 0)");
    st.bind(0, &centerId);
    st.bind(1, &typeId);
    st.bind(2, &capacity);
    nanodbc::execute(st);
  });

  check("F  SET NOCOUNT ON; INSERT ...; SELECT SCOPE_IDENTITY()", [&] {
    nanodbc::transaction txn(conn);
    nanodbc::statement st(conn, std::string("SET NOCOUNT ON; ") + insertValues +
                                    "VALUES (?, ?, DATEADD(DAY, 402, CAST(GETDATE() AS DATE)), '09:00', ?, 0); "
                                    "SELECT CAST(SCOPE_IDENTITY() AS INT);");
    st.bind(0, &centerId);
    st.bind(1, &typeId);
    st.bind(2, &capacity);
    auto r = nanodbc::execute(st);
    if (!r.next()) throw std::runtime_error("no id returned");
    (void)r.get<int>(0);
  });

  check("G  INSERT ... OUTPUT with CAST(? AS INT) markers", [&] {
    nanodbc::transaction txn(conn);
    nanodbc::statement st(conn, std::string(insertValues) +
                                    "OUTPUT INSERTED.SlotId VALUES (CAST(? AS INT), CAST(? AS INT), "
                                    "DATEADD(DAY, 403, CAST(GETDATE() AS DATE)), '09:00', CAST(? AS INT), 0)");
    st.bind(0, &centerId);
    st.bind(1, &typeId);
    st.bind(2, &capacity);
    auto r = nanodbc::execute(st);
    if (!r.next()) throw std::runtime_error("no id returned");
    (void)r.get<int>(0);
  });

  check("H  SELECT ... WITH (UPDLOCK, HOLDLOCK) WHERE SlotId = ?  (inside a transaction)", [&] {
    nanodbc::transaction txn(conn);
    nanodbc::statement st(conn, "SELECT SlotId, Capacity FROM dbo.Slots WITH (UPDLOCK, HOLDLOCK) WHERE SlotId = ?");
    st.bind(0, &slotId);
    auto r = nanodbc::execute(st);
    if (!r.next()) throw std::runtime_error("no row returned");
  });

  check("I  INSERT ... OUTPUT with no parameters at all (values written into the SQL text)", [&] {
    nanodbc::transaction txn(conn);
    auto r = nanodbc::execute(conn, std::string(insertValues) + "OUTPUT INSERTED.SlotId VALUES (" + std::to_string(centerId) + ", " +
                                        std::to_string(typeId) + ", DATEADD(DAY, 404, CAST(GETDATE() AS DATE)), '09:00', 2, 0)");
    if (!r.next()) throw std::runtime_error("no id returned");
    (void)r.get<int>(0);
  });


  // ---- part 2: our own repository functions, one transaction that is rolled back at the end ----
  std::cout << "\nPart 2: repository functions (nothing is saved)\n";
  {
    nanodbc::transaction txn(conn);
    int visaId = 0, tmpSlot = 0, bookingId = 0;
    check("setup: pick a visa of the same type", [&] {
      auto r = nanodbc::execute(conn, "SELECT TOP 1 VisaId FROM dbo.Visas WHERE VisaTypeId = " + std::to_string(typeId));
      if (!r.next()) throw std::runtime_error("no visa");
      visaId = r.get<int>(0);
    });
    check("setup: temporary slot (SQL text only)", [&] {
      auto r = nanodbc::execute(conn, std::string("INSERT INTO dbo.Slots (CenterId, VisaTypeId, SlotDate, SlotTime, Capacity, BookedCount) ") +
                                          "OUTPUT INSERTED.SlotId VALUES (" + std::to_string(centerId) + ", " + std::to_string(typeId) +
                                          ", DATEADD(DAY, 410, CAST(GETDATE() AS DATE)), '09:00', 3, 0)");
      if (!r.next()) throw std::runtime_error("no id");
      tmpSlot = r.get<int>(0);
    });
    check("repo::now", [&] { if (repo::now(conn).date.empty()) throw std::runtime_error("empty date"); });
    check("repo::visaById", [&] { if (!repo::visaById(conn, visaId)) throw std::runtime_error("not found"); });
    check("repo::requiredDocs", [&] { repo::requiredDocs(conn, visaId); });
    check("repo::visas (no filter)", [&] { repo::visas(conn, VisaFilter{}); });
    check("repo::visas (country + type + fee + days)", [&] {
      VisaFilter f;
      f.country = "SA";
      f.type = "TOURIST";
      f.hasMaxFee = true;
      f.maxFee = 500;
      f.hasMaxDays = true;
      f.maxProcessingDays = 60;
      repo::visas(conn, f);
    });
    check("repo::countries / visaTypes / cities / centers / connections", [&] {
      repo::countries(conn);
      repo::visaTypes(conn);
      repo::cities(conn);
      repo::centers(conn);
      repo::connections(conn);
    });
    check("repo::freeSlotsForType", [&] { repo::freeSlotsForType(conn, typeId); });
    check("repo::upcomingFreeSlots", [&] { repo::upcomingFreeSlots(conn, centerId, typeId, 5); });
    check("repo::lockSlot", [&] { if (!repo::lockSlot(conn, tmpSlot)) throw std::runtime_error("not found"); });
    check("repo::referenceExists", [&] { repo::referenceExists(conn, "VB-NOPE0000"); });
    check("repo::adjustBooked(+1)", [&] { repo::adjustBooked(conn, tmpSlot, +1); });
    check("repo::insertBooking", [&] {
      NewBooking nb;
      nb.reference = "VB-DIAG0001";
      nb.status = "PaymentPending";
      nb.userId = userId;
      nb.visaId = visaId;
      nb.slotId = tmpSlot;
      nb.fee = 42.5;
      bookingId = repo::insertBooking(conn, nb);
    });
    check("repo::insertApplicant (gender/phone/email empty = NULL)", [&] {
      ApplicantRow a;
      a.fullName = "Test Applicant";
      a.passportNumber = "TEST12345";
      a.nationality = "Egyptian";
      a.dateOfBirth = "1990-05-17";
      a.passportExpiry = "2045-01-01";
      repo::insertApplicant(conn, bookingId, a);
    });
    check("repo::insertHistory (old status NULL)", [&] { repo::insertHistory(conn, bookingId, "", "Submitted", "Booking created", userId); });
    check("repo::insertHistory (changedBy NULL)", [&] { repo::insertHistory(conn, bookingId, "Submitted", "PaymentPending", "Waiting for payment", 0); });
    check("repo::bookingById", [&] { if (!repo::bookingById(conn, bookingId)) throw std::runtime_error("not found"); });
    check("repo::bookingByReference", [&] { if (!repo::bookingByReference(conn, "VB-DIAG0001")) throw std::runtime_error("not found"); });
    check("repo::bookingsForUser", [&] { repo::bookingsForUser(conn, userId); });
    check("repo::applicantFor", [&] { if (!repo::applicantFor(conn, bookingId)) throw std::runtime_error("not found"); });
    check("repo::timelineFor", [&] { if (repo::timelineFor(conn, bookingId).size() != 2) throw std::runtime_error("expected 2 entries"); });
    check("repo::lockBooking", [&] { if (!repo::lockBooking(conn, bookingId)) throw std::runtime_error("not found"); });
    check("repo::updateBookingStatus", [&] { repo::updateBookingStatus(conn, bookingId, "Cancelled"); });
    check("repo::updateBookingSlot", [&] { repo::updateBookingSlot(conn, bookingId, tmpSlot); });
    check("repo::releaseSlot", [&] { repo::releaseSlot(conn, tmpSlot); });
    check("repo::userByEmail / userById / cityExists", [&] {
      auto u = repo::userByEmail(conn, email);
      if (!u) throw std::runtime_error("user not found by email");
      if (!repo::userById(conn, u->id)) throw std::runtime_error("user not found by id");
      repo::cityExists(conn, 1);
    });
  }

  std::cout << "\n" << (g_failures == 0 ? "All shapes work." : "Some shapes failed - send this whole output back.") << "\n";
  return g_failures == 0 ? 0 : 1;
}
