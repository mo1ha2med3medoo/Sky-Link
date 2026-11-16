#include <stdexcept>

#include "core/validation.hpp"
#include "db/query.hpp"
#include "repositories/repositories.hpp"

namespace repo {
namespace {

using db::nvarcharOut;
using db::Query;

std::string N(const std::string& expr) { return nvarcharOut(expr); }

// A validated YYYY-MM-DD becomes a SQL date literal (digits and dashes only, cannot inject SQL).
std::string dateLit(const std::string& iso) {
  if (!validation::parseDate(iso)) throw std::invalid_argument("invalid date");
  return "CAST('" + iso + "' AS DATE)";
}

std::string bookingSelect() {
  return "SELECT b.BookingId, b.ReferenceCode, b.UserId, b.Status, CAST(b.FeeAmount AS FLOAT), v.Currency, "
         "CONVERT(VARCHAR(10), b.TravelDate, 23), CONVERT(VARCHAR(19), b.CreatedAt, 126), "
         "CONVERT(VARCHAR(19), b.UpdatedAt, 126), v.VisaId, co.Code, " + N("co.NameEn") + ", " + N("co.NameAr") +
         ", t.Code, " + N("t.NameEn") + ", " + N("t.NameAr") +
         ", s.SlotId, CONVERT(VARCHAR(10), s.SlotDate, 23), CONVERT(VARCHAR(8), s.SlotTime, 108), "
         "ce.CenterId, ce.Code, " + N("ce.NameEn") + ", " + N("ce.NameAr") + ", ci.CityId, " + N("ci.NameEn") + ", " +
         N("ci.NameAr") +
         " FROM dbo.Bookings b JOIN dbo.Visas v ON v.VisaId = b.VisaId "
         "JOIN dbo.Countries co ON co.CountryId = v.CountryId JOIN dbo.VisaTypes t ON t.VisaTypeId = v.VisaTypeId "
         "JOIN dbo.Slots s ON s.SlotId = b.SlotId JOIN dbo.Centers ce ON ce.CenterId = s.CenterId "
         "JOIN dbo.Cities ci ON ci.CityId = ce.CityId";
}

BookingRow mapBooking(nanodbc::result& r) {
  BookingRow b;
  b.id = db::num(r, 0);
  b.reference = db::str(r, 1);
  b.userId = db::num(r, 2);
  b.status = db::str(r, 3);
  b.fee = db::dbl(r, 4);
  b.currency = db::str(r, 5);
  b.travelDate = db::str(r, 6);
  b.createdAt = db::str(r, 7);
  b.updatedAt = db::str(r, 8);
  b.visaId = db::num(r, 9);
  b.countryCode = db::str(r, 10);
  b.countryNameEn = db::ntext(r, 11);
  b.countryNameAr = db::ntext(r, 12);
  b.typeCode = db::str(r, 13);
  b.typeNameEn = db::ntext(r, 14);
  b.typeNameAr = db::ntext(r, 15);
  b.slotId = db::num(r, 16);
  b.slotDate = db::str(r, 17);
  b.slotTime = db::str(r, 18);
  b.centerId = db::num(r, 19);
  b.centerCode = db::str(r, 20);
  b.centerNameEn = db::ntext(r, 21);
  b.centerNameAr = db::ntext(r, 22);
  b.cityId = db::num(r, 23);
  b.cityNameEn = db::ntext(r, 24);
  b.cityNameAr = db::ntext(r, 25);
  return b;
}

}  // namespace

std::vector<BookingRow> bookingsForUser(nanodbc::connection& conn, int userId) {
  Query q(conn, bookingSelect() + " WHERE b.UserId = ? ORDER BY b.CreatedAt DESC, b.BookingId DESC");
  q.i(userId);
  auto r = q.run();
  std::vector<BookingRow> out;
  while (r.next()) out.push_back(mapBooking(r));
  return out;
}

std::optional<BookingRow> bookingById(nanodbc::connection& conn, int id) {
  Query q(conn, bookingSelect() + " WHERE b.BookingId = ?");
  q.i(id);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  return mapBooking(r);
}

std::optional<BookingRow> bookingByReference(nanodbc::connection& conn, const std::string& reference) {
  Query q(conn, bookingSelect() + " WHERE b.ReferenceCode = ?");
  q.s(reference);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  return mapBooking(r);
}

std::optional<ApplicantRow> applicantFor(nanodbc::connection& conn, int bookingId) {
  Query q(conn, "SELECT " + N("FullName") + ", PassportNumber, " + N("Nationality") +
                    ", CONVERT(VARCHAR(10), DateOfBirth, 23), Gender, CONVERT(VARCHAR(10), PassportExpiry, 23), "
                    "Phone, Email FROM dbo.Applicants WHERE BookingId = ? ORDER BY ApplicantId");
  q.i(bookingId);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  ApplicantRow a;
  a.fullName = db::ntext(r, 0);
  a.passportNumber = db::str(r, 1);
  a.nationality = db::ntext(r, 2);
  a.dateOfBirth = db::str(r, 3);
  a.gender = db::str(r, 4);
  a.passportExpiry = db::str(r, 5);
  a.phone = db::str(r, 6);
  a.email = db::str(r, 7);
  return a;
}

std::vector<TimelineEntry> timelineFor(nanodbc::connection& conn, int bookingId) {
  Query q(conn, "SELECT OldStatus, NewStatus, " + N("Note") +
                    ", CONVERT(VARCHAR(19), ChangedAt, 126) FROM dbo.StatusHistory WHERE BookingId = ? "
                    "ORDER BY ChangedAt, HistoryId");
  q.i(bookingId);
  auto r = q.run();
  std::vector<TimelineEntry> out;
  while (r.next()) {
    TimelineEntry e;
    e.oldStatus = db::str(r, 0);
    e.newStatus = db::str(r, 1);
    e.note = db::ntext(r, 2);
    e.changedAt = db::str(r, 3);
    out.push_back(e);
  }
  return out;
}

bool referenceExists(nanodbc::connection& conn, const std::string& reference) {
  Query q(conn, "SELECT 1 FROM dbo.Bookings WHERE ReferenceCode = ?");
  q.s(reference);
  return q.run().next();
}

int insertBooking(nanodbc::connection& conn, const NewBooking& b) {
  std::string sql =
      "INSERT INTO dbo.Bookings (ReferenceCode, UserId, VisaId, SlotId, Status, FeeAmount, TravelDate) "
      "OUTPUT INSERTED.BookingId VALUES (?, ?, ?, ?, ?, ?, " +
      (b.travelDate.empty() ? std::string("NULL") : dateLit(b.travelDate)) + ")";
  Query q(conn, sql);
  q.s(b.reference).i(b.userId).i(b.visaId).i(b.slotId).s(b.status).d(b.fee);
  auto r = q.run();
  if (!r.next()) throw std::runtime_error("insert booking returned no id");
  return r.get<int>(0);
}

void insertApplicant(nanodbc::connection& conn, int bookingId, const ApplicantRow& a) {
  Query q(conn,
          "INSERT INTO dbo.Applicants (BookingId, FullName, PassportNumber, Nationality, DateOfBirth, Gender, "
          "PassportExpiry, Phone, Email) VALUES (?, " + db::nlit(a.fullName) + ", ?, " + db::nlit(a.nationality) + ", " +
          dateLit(a.dateOfBirth) + ", ?, " + dateLit(a.passportExpiry) + ", ?, ?)");
  q.i(bookingId).s(a.passportNumber);
  if (a.gender.empty()) q.null(); else q.s(a.gender);
  if (a.phone.empty()) q.null(); else q.s(a.phone);
  if (a.email.empty()) q.null(); else q.s(a.email);
  q.run();
}

void insertHistory(nanodbc::connection& conn, int bookingId, const std::string& oldStatus,
                   const std::string& newStatus, const std::string& note, int changedBy) {
  Query q(conn, "INSERT INTO dbo.StatusHistory (BookingId, OldStatus, NewStatus, Note, ChangedBy) VALUES (?, ?, ?, " +
                    db::nlitOrNull(note) + ", ?)");
  q.i(bookingId);
  if (oldStatus.empty()) q.null(); else q.s(oldStatus);
  q.s(newStatus);
  if (changedBy == 0) q.null(); else q.i(changedBy);
  q.run();
}

std::optional<BookingLock> lockBooking(nanodbc::connection& conn, int bookingId) {
  Query q(conn, "SELECT BookingId, UserId, SlotId, VisaId, Status, ReferenceCode FROM dbo.Bookings WITH (UPDLOCK, ROWLOCK) "
                "WHERE BookingId = ?");
  q.i(bookingId);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  BookingLock b;
  b.id = db::num(r, 0);
  b.userId = db::num(r, 1);
  b.slotId = db::num(r, 2);
  b.visaId = db::num(r, 3);
  b.status = db::str(r, 4);
  b.reference = db::str(r, 5);
  return b;
}

void updateBookingStatus(nanodbc::connection& conn, int bookingId, const std::string& status) {
  Query q(conn, "UPDATE dbo.Bookings SET Status = ?, UpdatedAt = SYSUTCDATETIME() WHERE BookingId = ?");
  q.s(status).i(bookingId);
  q.run();
}

void updateBookingSlot(nanodbc::connection& conn, int bookingId, int slotId) {
  Query q(conn, "UPDATE dbo.Bookings SET SlotId = ?, UpdatedAt = SYSUTCDATETIME() WHERE BookingId = ?");
  q.i(slotId).i(bookingId);
  q.run();
}

}  // namespace repo
