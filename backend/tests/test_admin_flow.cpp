// Integration tests for the admin back-end against the real database (run database/reset-demo.ps1 first).
// Everything a test changes is put back or deleted. Skipped when the database is not reachable.
#include <functional>
#include <string>

#include <gtest/gtest.h>

#include "algorithms/benchmark.hpp"
#include "core/api_error.hpp"
#include "db_fixture.hpp"
#include "services/admin_service.hpp"
#include "services/payment_service.hpp"

using dbtest::Fixture;
using dbtest::makeInput;
using nlohmann::json;

namespace {

struct Services {
  BookingService bookings;
  PaymentService pay;
  CatalogService catalog;
  AppointmentService appointments;
  AdminService admin;
  explicit Services(db::ConnectionPool& pool) : bookings(pool), pay(pool, bookings), catalog(pool), appointments(pool, catalog), admin(pool, bookings, catalog, appointments) {}
};

// Runs a clean-up even when an assertion fails halfway through a test.
struct Defer {
  std::function<void()> fn;
  ~Defer() {
    try {
      fn();
    } catch (...) {
    }
  }
};

// The error code of a call that is expected to fail ("none" if it did not).
std::string codeOf(const std::function<void()>& call) {
  try {
    call();
    return "none";
  } catch (const ApiError& e) {
    return e.code();
  }
}

PayInput goodCard(int bookingId) {
  PayInput p;
  p.bookingId = bookingId;
  p.cardNumber = "4242 4242 4242 4242";
  p.cardHolder = "Test Holder";
  p.expiry = "12/35";
  p.cvc = "123";
  return p;
}

int auditRows(Fixture& fx, const std::string& action, int entityId) {
  return fx.scalar("SELECT COUNT(*) FROM dbo.AuditLog WHERE ActionType = '" + action + "' AND EntityId = '" + std::to_string(entityId) + "' AND UserId = " +
                   std::to_string(fx.adminId) + " AND CreatedAt >= CAST('" + fx.startedAt + "' AS DATETIME2)");
}

#define INIT_OR_SKIP(fx)                                                \
  std::string skipReason;                                               \
  if (!(fx).init(skipReason)) GTEST_SKIP() << "database not available: " << skipReason

}  // namespace

TEST(AdminFlow, ChangingAVisaFeeIsSavedAndAudited) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  AuditCtx ac{fx.adminId, "127.0.0.1"};
  const json visas = sv.admin.visas(0, 0);
  const int visaId = visas.at(0)["id"].get<int>();
  const double oldFee = visas.at(0)["fee"].get<double>();
  Defer restore{[&] {
    json b = json::object();
    b["fee"] = oldFee;
    sv.admin.updateVisa(visaId, b, ac);
  }};

  json body = json::object();
  body["fee"] = oldFee + 7.5;
  const json updated = sv.admin.updateVisa(visaId, body, ac);
  EXPECT_EQ(updated["fee"].get<double>(), oldFee + 7.5);
  EXPECT_EQ(sv.catalog.visaDetail(visaId).visa.fee, oldFee + 7.5);  // the public API sees it at once
  EXPECT_EQ(auditRows(fx, "visa.update", visaId), 1);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.AuditLog WHERE ActionType = 'visa.update' AND EntityId = '" + std::to_string(visaId) + "' AND Details LIKE N'%\"fee\"%'"), 1);

  json bad = json::object();
  bad["fee"] = -1;
  EXPECT_EQ(codeOf([&] { sv.admin.updateVisa(visaId, bad, ac); }), "VALIDATION_ERROR");
  EXPECT_EQ(sv.catalog.visaDetail(visaId).visa.fee, oldFee + 7.5);  // a rejected change saves nothing
  EXPECT_EQ(codeOf([&] { sv.admin.updateVisa(999999, body, ac); }), "VISA_NOT_FOUND");
}

TEST(AdminFlow, AddingChangingAndRemovingAGraphEdge) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  AuditCtx ac{fx.adminId, "127.0.0.1"};
  const int cairo = fx.scalar("SELECT CenterId FROM dbo.Centers WHERE Code = 'CAI-DT'");
  const int aswan = fx.scalar("SELECT CenterId FROM dbo.Centers WHERE Code = 'ASW-01'");
  ASSERT_TRUE(cairo > 0 && aswan > 0);
  const int lo = cairo < aswan ? cairo : aswan, hi = cairo < aswan ? aswan : cairo;
  ASSERT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.CenterConnections WHERE FromCenterId = " + std::to_string(lo) + " AND ToCenterId = " + std::to_string(hi)), 0);
  Defer cleanup{[&] {
    fx.scalar("DELETE FROM dbo.CenterConnections WHERE FromCenterId = " + std::to_string(lo) + " AND ToCenterId = " + std::to_string(hi) + "; SELECT 0");
    sv.appointments.reloadGraph();
  }};

  json body = json::object();
  body["fromCenterId"] = hi;  // given in the "wrong" order on purpose: it is stored smaller id first
  body["toCenterId"] = lo;
  body["minutes"] = 777;
  const json created = sv.admin.createConnection(body, ac);
  const int edgeId = created["id"].get<int>();
  EXPECT_EQ(fx.scalar("SELECT FromCenterId FROM dbo.CenterConnections WHERE ConnectionId = " + std::to_string(edgeId)), lo);
  EXPECT_EQ(auditRows(fx, "connection.create", edgeId), 1);

  EXPECT_EQ(codeOf([&] { sv.admin.createConnection(body, ac); }), "DUPLICATE");
  json self = json::object();
  self["fromCenterId"] = cairo;
  self["toCenterId"] = cairo;
  self["minutes"] = 10;
  EXPECT_EQ(codeOf([&] { sv.admin.createConnection(self, ac); }), "VALIDATION_ERROR");
  json zero = body;
  zero["minutes"] = 0;
  EXPECT_EQ(codeOf([&] { sv.admin.createConnection(zero, ac); }), "VALIDATION_ERROR");

  json change = json::object();
  change["minutes"] = 500;
  sv.admin.updateConnection(edgeId, change, ac);
  EXPECT_EQ(fx.scalar("SELECT TravelMinutes FROM dbo.CenterConnections WHERE ConnectionId = " + std::to_string(edgeId)), 500);
  EXPECT_EQ(auditRows(fx, "connection.update", edgeId), 1);

  const json list = sv.admin.connections();
  EXPECT_EQ(list["unreachable"].size(), static_cast<std::size_t>(0));  // the demo graph is connected
  sv.admin.deleteConnection(edgeId, ac);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.CenterConnections WHERE ConnectionId = " + std::to_string(edgeId)), 0);
  EXPECT_EQ(codeOf([&] { sv.admin.deleteConnection(edgeId, ac); }), "CONNECTION_NOT_FOUND");
}

TEST(AdminFlow, BulkSlotsAreCreatedOnceAndProtectedWhenBooked) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  AuditCtx ac{fx.adminId, "127.0.0.1"};
  const std::string from = fx.scalarText("SELECT CONVERT(VARCHAR(10), DATEADD(DAY, 400, CAST(GETDATE() AS DATE)), 23)");
  const std::string to = fx.scalarText("SELECT CONVERT(VARCHAR(10), DATEADD(DAY, 406, CAST(GETDATE() AS DATE)), 23)");

  json body = json::object();
  body["centerId"] = fx.centerId;
  body["visaTypeId"] = fx.visaTypeId;
  body["from"] = from;
  body["to"] = to;
  body["times"] = json::array();
  body["times"].push_back("08:15");
  body["times"].push_back("10:45");
  body["capacity"] = 3;
  const json first = sv.admin.createSlots(body, ac);
  EXPECT_TRUE(first["created"].get<int>() >= 8);  // a week, Friday and Saturday skipped, two times a day
  EXPECT_EQ(first["created"].get<int>(), first["requested"].get<int>());
  const json again = sv.admin.createSlots(body, ac);  // the same request creates nothing new
  EXPECT_EQ(again["created"].get<int>(), 0);
  EXPECT_EQ(again["skipped"].get<int>(), first["requested"].get<int>());

  // from here the fixture removes the slots (and anything booked in them)
  const json made = sv.admin.slots(fx.centerId, fx.visaTypeId, from, to, 100);
  for (const auto& s : made) fx.slots.push_back(s["id"].get<int>());
  ASSERT_TRUE(made.size() >= 8);
  const int slot = made.at(0)["id"].get<int>();

  json capacity = json::object();
  capacity["capacity"] = 5;
  EXPECT_EQ(sv.admin.updateSlot(slot, capacity, ac)["capacity"].get<int>(), 5);

  const int b1 = sv.bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  sv.bookings.create(fx.userB, makeInput(fx.visaId, slot));
  json low = json::object();
  low["capacity"] = 1;
  EXPECT_EQ(codeOf([&] { sv.admin.updateSlot(slot, low, ac); }), "BELOW_BOOKED");  // two people are booked
  EXPECT_EQ(codeOf([&] { sv.admin.deleteSlot(slot, ac); }), "HAS_BOOKINGS");

  const int spare = made.at(1)["id"].get<int>();
  EXPECT_EQ(sv.admin.deleteSlot(spare, ac)["deleted"].get<bool>(), true);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.Slots WHERE SlotId = " + std::to_string(spare)), 0);
  (void)b1;

  json other = body;
  other["centerId"] = fx.scalar("SELECT CenterId FROM dbo.Centers WHERE Code = 'ASW-01'");
  other["visaTypeId"] = fx.scalar("SELECT VisaTypeId FROM dbo.VisaTypes WHERE Code = 'HAJJ'");
  EXPECT_EQ(codeOf([&] { sv.admin.createSlots(other, ac); }), "CENTER_DOES_NOT_SERVE_TYPE");
  json backwards = body;
  backwards["from"] = to;
  backwards["to"] = from;
  EXPECT_EQ(codeOf([&] { sv.admin.createSlots(backwards, ac); }), "VALIDATION_ERROR");
}

TEST(AdminFlow, CountriesKeepArabicNamesAndRefuseToDeleteUsedOnes) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  AuditCtx ac{fx.adminId, "127.0.0.1"};
  Defer cleanup{[&] { fx.scalar("DELETE FROM dbo.Countries WHERE Code = 'ZZ'; SELECT 0"); }};

  json body = json::object();
  body["code"] = "zz";  // lower case is accepted and stored in capitals
  body["nameEn"] = "Testland";
  body["nameAr"] = "أرض الاختبار";
  body["region"] = "Test";
  const json created = sv.admin.createCountry(body, ac);
  const int id = created["id"].get<int>();
  EXPECT_EQ(created["code"].get<std::string>(), "ZZ");
  EXPECT_EQ(created["nameAr"].get<std::string>(), "أرض الاختبار");  // Arabic survives the round trip
  EXPECT_EQ(auditRows(fx, "country.create", id), 1);
  EXPECT_EQ(codeOf([&] { sv.admin.createCountry(body, ac); }), "DUPLICATE");
  json badCode = body;
  badCode["code"] = "Z1";
  EXPECT_EQ(codeOf([&] { sv.admin.createCountry(badCode, ac); }), "VALIDATION_ERROR");

  json off = json::object();
  off["isActive"] = false;
  EXPECT_EQ(sv.admin.updateCountry(id, off, ac)["isActive"].get<bool>(), false);
  bool visible = false;
  for (const auto& c : sv.catalog.snapshot()->countries) visible = visible || c.code == "ZZ";
  EXPECT_FALSE(visible);  // inactive countries disappear from the public catalog

  const int saudi = fx.scalar("SELECT CountryId FROM dbo.Countries WHERE Code = 'SA'");
  EXPECT_EQ(codeOf([&] { sv.admin.deleteCountry(saudi, ac); }), "IN_USE");  // it has visas
  EXPECT_EQ(sv.admin.deleteCountry(id, ac)["deleted"].get<bool>(), true);
  EXPECT_EQ(codeOf([&] { sv.admin.deleteCountry(id, ac); }), "COUNTRY_NOT_FOUND");
}

TEST(AdminFlow, AgentsCanBeCreatedAndDeactivatedButAdminsAreProtected) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  AuditCtx ac{fx.adminId, "127.0.0.1"};
  const std::string email = "test-agent-" + fx.scalarText("SELECT CONVERT(VARCHAR(30), DATEDIFF_BIG(MILLISECOND, '2020-01-01', SYSUTCDATETIME()))") + "@visa-demo.example";  // unique for every run
  Defer cleanup{[&] {
    fx.scalar("DELETE a FROM dbo.AgentAvailability a JOIN dbo.Users u ON u.UserId = a.AgentId WHERE u.Email = '" + email + "'; SELECT 0");
    fx.scalar("DELETE FROM dbo.Users WHERE Email = '" + email + "'; SELECT 0");
  }};

  json body = json::object();
  body["fullName"] = "Test Agent";
  body["email"] = email;
  body["password"] = "Agent@12345";
  const json agent = sv.admin.createAgent(body, ac);
  const int id = agent["id"].get<int>();
  EXPECT_EQ(agent["role"].get<std::string>(), "Agent");
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.AgentAvailability WHERE AgentId = " + std::to_string(id)), 1);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.AuditLog WHERE ActionType = 'user.create' AND EntityId = '" + std::to_string(id) + "' AND Details LIKE N'%password%'"), 0);  // never in the log
  EXPECT_EQ(auditRows(fx, "user.create", id), 1);
  EXPECT_EQ(codeOf([&] { sv.admin.createAgent(body, ac); }), "EMAIL_TAKEN");
  json weak = body;
  weak["email"] = "other-" + email;
  weak["password"] = "short";
  EXPECT_EQ(codeOf([&] { sv.admin.createAgent(weak, ac); }), "VALIDATION_ERROR");

  json off = json::object();
  off["isActive"] = false;
  EXPECT_EQ(sv.admin.setUserActive(id, off, ac)["isActive"].get<bool>(), false);
  EXPECT_EQ(codeOf([&] { sv.admin.setUserActive(fx.adminId, off, ac); }), "CANNOT_DEACTIVATE_SELF");
  EXPECT_EQ(codeOf([&] { sv.admin.setUserActive(fx.adminId, off, AuditCtx{fx.userA, "x"}); }), "ADMIN_PROTECTED");
  EXPECT_EQ(codeOf([&] { sv.admin.setUserActive(999999, off, ac); }), "USER_NOT_FOUND");
}

TEST(AdminFlow, ApplicationsSearchSortAndReviewWorkEndToEnd) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  AuditCtx ac{fx.adminId, "127.0.0.1"};

  BookingQuery all;
  const json everything = sv.admin.bookings(all, 1000, 0);
  EXPECT_TRUE(everything["total"].get<int>() >= 50);  // the demo data

  const std::string reference = everything["items"].at(0)["reference"].get<std::string>();
  BookingQuery byRef;
  byRef.q = reference;
  EXPECT_EQ(sv.admin.bookings(byRef, 10, 0)["items"].at(0)["reference"].get<std::string>(), reference);

  BookingQuery paid;
  paid.status = "Paid";
  paid.sortBy = "fee";
  paid.order = "asc";
  paid.algorithm = "quick";
  const json paidList = sv.admin.bookings(paid, 1000, 0);
  double last = -1;
  bool sorted = true, onlyPaid = true;
  for (const auto& b : paidList["items"]) {
    sorted = sorted && b["fee"].get<double>() >= last;
    last = b["fee"].get<double>();
    onlyPaid = onlyPaid && b["status"].get<std::string>() == "Paid";
  }
  EXPECT_TRUE(sorted);
  EXPECT_TRUE(onlyPaid);

  // review a fresh application: pay, move it forward, and see it in the audit log
  const int slot = fx.makeSlot(348, 2);
  const int id = sv.bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  sv.pay.pay(fx.userA, goodCard(id));
  const json detail = sv.admin.bookingDetail(id, fx.adminId);
  EXPECT_EQ(detail["status"].get<std::string>(), "Paid");
  EXPECT_EQ(detail["payments"].size(), static_cast<std::size_t>(1));
  EXPECT_EQ(detail["allowedNextStatuses"].size(), static_cast<std::size_t>(2));  // DocumentsUnderReview or Cancelled
  EXPECT_EQ(codeOf([&] { sv.admin.changeBookingStatus(id, "Approved", "", ac); }), "INVALID_TRANSITION");
  const json moved = sv.admin.changeBookingStatus(id, "DocumentsUnderReview", "Documents received", ac);
  EXPECT_EQ(moved["status"].get<std::string>(), "DocumentsUnderReview");
  EXPECT_EQ(auditRows(fx, "booking.status", id), 1);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.Notifications WHERE BookingId = " + std::to_string(id) + " AND Title = N'status.DocumentsUnderReview'"), 1);
  EXPECT_EQ(codeOf([&] { sv.admin.changeBookingStatus(999999, "Paid", "", ac); }), "BOOKING_NOT_FOUND");
}

TEST(AdminFlow, DashboardNumbersAddUp) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  const json stats = sv.admin.stats();
  const int bookings = stats["totals"]["bookings"].get<int>();
  EXPECT_EQ(bookings, fx.scalar("SELECT COUNT(*) FROM dbo.Bookings"));
  int byStatus = 0;
  for (const auto& s : stats["bookingsByStatus"]) byStatus += s["count"].get<int>();
  EXPECT_EQ(byStatus, bookings);
  int perCenter = 0;
  for (const auto& s : stats["bookingsPerCenter"]) perCenter += s["count"].get<int>();
  EXPECT_EQ(perCenter, bookings);
  EXPECT_EQ(stats["totals"]["successfulPayments"].get<int>(), fx.scalar("SELECT COUNT(*) FROM dbo.Payments WHERE Status = 'Success'"));
  EXPECT_TRUE(stats["totals"]["revenue"].get<double>() > 0);
  EXPECT_TRUE(stats["topCountries"].size() > 0);
}

TEST(AdminFlow, CsvExportsStartWithAByteOrderMarkAndHaveOneLinePerRow) {
  Fixture fx;
  INIT_OR_SKIP(fx);
  Services sv(*fx.pool);
  const std::string bookings = sv.admin.bookingsCsv(BookingQuery{});
  EXPECT_EQ(bookings.substr(0, 3), "\xEF\xBB\xBF");
  EXPECT_NE(bookings.find("Reference,Status,Applicant"), std::string::npos);
  std::size_t lines = 0;
  for (std::size_t p = bookings.find("\r\n"); p != std::string::npos; p = bookings.find("\r\n", p + 2)) ++lines;
  EXPECT_EQ(static_cast<int>(lines), fx.scalar("SELECT COUNT(*) FROM dbo.Bookings") + 1);  // header + one per booking
  BookingQuery cancelled;
  cancelled.status = "Cancelled";
  const std::string some = sv.admin.bookingsCsv(cancelled);
  EXPECT_EQ(some.find(",Paid,"), std::string::npos);
  EXPECT_NE(sv.admin.paymentsCsv().find("Payment id,Booking reference"), std::string::npos);
}

TEST(AdminFlow, BenchmarksReturnTheTimingsOfEveryAlgorithm) {
  const json report = json::parse(algo::bench::runBenchmarksJson(true));
  EXPECT_EQ(report["algorithms"].size(), static_cast<std::size_t>(9));
  EXPECT_EQ(report["quick"].get<bool>(), true);
  for (const auto& a : report["algorithms"]) {
    EXPECT_TRUE(a["points"].size() >= 2);
    for (const auto& p : a["points"]) EXPECT_TRUE(p["ms"].get<double>() >= 0);
  }
}
