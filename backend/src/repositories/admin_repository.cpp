#include "repositories/admin_repository.hpp"

#include <stdexcept>

#include "core/validation.hpp"
#include "db/json_rows.hpp"
#include "db/query.hpp"

namespace repo {
namespace {

using db::Query;
using nlohmann::json;

std::string N(const std::string& expr) { return db::nvarcharOut(expr); }

std::string dateLit(const std::string& iso) {
  if (!validation::parseDate(iso)) throw std::invalid_argument("invalid date");
  return "CAST('" + iso + "' AS DATE)";
}

int firstId(Query& q) {
  auto r = q.run();
  if (!r.next()) throw std::runtime_error("insert returned no id");
  return r.get<int>(0);
}

}  // namespace

// ------------------------------------------------------------------ dashboard
json adminStats(nanodbc::connection& conn) {
  json out = json::object();
  {
    Query q(conn,
            "SELECT (SELECT COUNT(*) FROM dbo.Users WHERE Role = 'User'), (SELECT COUNT(*) FROM dbo.Bookings), "
            "(SELECT COUNT(*) FROM dbo.Bookings WHERE Status NOT IN ('Cancelled', 'Rejected', 'Approved')), "
            "CAST(ISNULL((SELECT SUM(Amount) FROM dbo.Payments WHERE Status = 'Success'), 0) AS FLOAT), "
            "(SELECT COUNT(*) FROM dbo.Payments WHERE Status = 'Success'), (SELECT COUNT(*) FROM dbo.Payments WHERE Status = 'Failed'), "
            "(SELECT COUNT(*) FROM dbo.Centers WHERE IsActive = 1), (SELECT COUNT(*) FROM dbo.Countries WHERE IsActive = 1), "
            "(SELECT COUNT(*) FROM dbo.Slots WHERE SlotDate >= CAST(GETDATE() AS DATE) AND BookedCount < Capacity)");
    const json rows = db::queryJson(q, "i:users,i:bookings,i:activeBookings,d:revenue,i:successfulPayments,i:failedPayments,i:centers,i:countries,i:freeSlots");
    out["totals"] = rows.is_array() && !rows.empty() ? rows.at(0) : json::object();
  }
  {
    Query q(conn, "SELECT Status, COUNT(*) FROM dbo.Bookings GROUP BY Status ORDER BY COUNT(*) DESC, Status");
    out["bookingsByStatus"] = db::queryJson(q, "s:status,i:count");
  }
  {
    Query q(conn, "SELECT c.Code, " + N("c.NameEn") + ", " + N("c.NameAr") + ", COUNT(*) FROM dbo.Bookings b JOIN dbo.Slots s ON s.SlotId = b.SlotId "
                  "JOIN dbo.Centers c ON c.CenterId = s.CenterId GROUP BY c.CenterId, c.Code, c.NameEn, c.NameAr ORDER BY COUNT(*) DESC, c.Code");
    out["bookingsPerCenter"] = db::queryJson(q, "s:code,n:nameEn,n:nameAr,i:count");
  }
  {
    Query q(conn, "SELECT CONVERT(VARCHAR(10), CAST(CreatedAt AS DATE), 23), CAST(SUM(Amount) AS FLOAT), COUNT(*) FROM dbo.Payments "
                  "WHERE Status = 'Success' AND CreatedAt >= DATEADD(DAY, -30, SYSUTCDATETIME()) GROUP BY CAST(CreatedAt AS DATE) ORDER BY 1");
    out["revenueByDay"] = db::queryJson(q, "s:date,d:amount,i:payments");
  }
  {
    Query q(conn, "SELECT TOP (6) co.Code, " + N("co.NameEn") + ", " + N("co.NameAr") + ", COUNT(*) FROM dbo.Bookings b JOIN dbo.Visas v ON v.VisaId = b.VisaId "
                  "JOIN dbo.Countries co ON co.CountryId = v.CountryId GROUP BY co.CountryId, co.Code, co.NameEn, co.NameAr ORDER BY COUNT(*) DESC, co.Code");
    out["topCountries"] = db::queryJson(q, "s:code,n:nameEn,n:nameAr,i:count");
  }
  {
    Query q(conn, "SELECT t.Code, " + N("t.NameEn") + ", " + N("t.NameAr") + ", COUNT(*) FROM dbo.Bookings b JOIN dbo.Visas v ON v.VisaId = b.VisaId "
                  "JOIN dbo.VisaTypes t ON t.VisaTypeId = v.VisaTypeId GROUP BY t.VisaTypeId, t.Code, t.NameEn, t.NameAr ORDER BY COUNT(*) DESC, t.Code");
    out["topVisaTypes"] = db::queryJson(q, "s:code,n:nameEn,n:nameAr,i:count");
  }
  {
    Query q(conn, "SELECT CONVERT(VARCHAR(10), DATEADD(WEEK, DATEDIFF(WEEK, 0, CreatedAt), 0), 23), COUNT(*) FROM dbo.Users WHERE Role = 'User' "
                  "GROUP BY DATEADD(WEEK, DATEDIFF(WEEK, 0, CreatedAt), 0) ORDER BY 1");
    out["userGrowth"] = db::queryJson(q, "s:week,i:users");
  }
  return out;
}

std::vector<AdminBookingRow> adminBookingRows(nanodbc::connection& conn, int limit) {
  if (limit < 1) limit = 1;
  if (limit > 5000) limit = 5000;
  Query q(conn,
          "SELECT TOP (" + std::to_string(limit) + ") b.BookingId, b.ReferenceCode, b.Status, CAST(b.FeeAmount AS FLOAT), v.Currency, "
          "CONVERT(VARCHAR(19), b.CreatedAt, 126), CONVERT(VARCHAR(10), s.SlotDate, 23), CONVERT(VARCHAR(8), s.SlotTime, 108), " +
              N("a.FullName") + ", a.PassportNumber, " + N("u.FullName") + ", u.Email, " + N("co.NameEn") + ", " + N("co.NameAr") + ", " +
              N("t.NameEn") + ", " + N("t.NameAr") + ", " + N("ce.NameEn") + ", " + N("ce.NameAr") +
              " FROM dbo.Bookings b JOIN dbo.Visas v ON v.VisaId = b.VisaId JOIN dbo.Countries co ON co.CountryId = v.CountryId "
              "JOIN dbo.VisaTypes t ON t.VisaTypeId = v.VisaTypeId JOIN dbo.Slots s ON s.SlotId = b.SlotId "
              "JOIN dbo.Centers ce ON ce.CenterId = s.CenterId JOIN dbo.Users u ON u.UserId = b.UserId "
              "LEFT JOIN dbo.Applicants a ON a.BookingId = b.BookingId ORDER BY b.BookingId DESC");
  auto r = q.run();
  std::vector<AdminBookingRow> out;
  while (r.next()) {
    AdminBookingRow x;
    x.id = db::num(r, 0);
    x.reference = db::str(r, 1);
    x.status = db::str(r, 2);
    x.fee = db::dbl(r, 3);
    x.currency = db::str(r, 4);
    x.createdAt = db::str(r, 5);
    x.appointmentDate = db::str(r, 6);
    x.appointmentTime = db::str(r, 7);
    x.applicantName = db::ntext(r, 8);
    x.passport = db::str(r, 9);
    x.userName = db::ntext(r, 10);
    x.userEmail = db::str(r, 11);
    x.countryNameEn = db::ntext(r, 12);
    x.countryNameAr = db::ntext(r, 13);
    x.typeNameEn = db::ntext(r, 14);
    x.typeNameAr = db::ntext(r, 15);
    x.centerNameEn = db::ntext(r, 16);
    x.centerNameAr = db::ntext(r, 17);
    out.push_back(x);
  }
  return out;
}

json paymentRowsForExport(nanodbc::connection& conn) {
  Query q(conn, "SELECT p.PaymentId, b.ReferenceCode, CAST(p.Amount AS FLOAT), p.Currency, p.CardLast4, p.Status, p.FailureReason, "
                "CONVERT(VARCHAR(19), p.CreatedAt, 126) FROM dbo.Payments p JOIN dbo.Bookings b ON b.BookingId = p.BookingId ORDER BY p.PaymentId");
  return db::queryJson(q, "i:id,s:reference,d:amount,s:currency,s:cardLast4,s:status,s:failureReason,s:createdAt");
}

json uploadedDocuments(nanodbc::connection& conn, int bookingId) {
  Query q(conn, "SELECT d.DocumentId, " + N("d.FileName") + ", d.StoredPath, d.ContentType, CAST(d.SizeBytes AS FLOAT), d.Status, " + N("rd.NameEn") + ", " +
                    N("rd.NameAr") + ", CONVERT(VARCHAR(19), d.UploadedAt, 126) FROM dbo.UploadedDocuments d "
                    "LEFT JOIN dbo.RequiredDocuments rd ON rd.DocId = d.RequiredDocId WHERE d.BookingId = ? ORDER BY d.DocumentId");
  q.i(bookingId);
  return db::queryJson(q, "i:id,n:fileName,s:path,s:contentType,d:sizeBytes,s:status,n:requirementEn,n:requirementAr,s:uploadedAt");
}

bool setUploadedDocumentStatus(nanodbc::connection& conn, int documentId, const std::string& status) {
  Query q(conn, "UPDATE dbo.UploadedDocuments SET Status = ? WHERE DocumentId = ?");
  q.s(status).i(documentId);
  return q.run().affected_rows() > 0;
}

// ------------------------------------------------------------------ countries
json adminCountries(nanodbc::connection& conn) {
  Query q(conn, "SELECT c.CountryId, c.Code, " + N("c.NameEn") + ", " + N("c.NameAr") + ", " + N("c.Region") +
                    ", c.IsActive, (SELECT COUNT(*) FROM dbo.Visas v WHERE v.CountryId = c.CountryId) FROM dbo.Countries c ORDER BY c.NameEn");
  return db::queryJson(q, "i:id,s:code,n:nameEn,n:nameAr,n:region,b:isActive,i:visaCount");
}

int insertCountry(nanodbc::connection& conn, const std::string& code, const std::string& nameEn, const std::string& nameAr,
                  const std::string& region, bool active) {
  Query q(conn, "INSERT INTO dbo.Countries (Code, NameEn, NameAr, Region, IsActive) OUTPUT INSERTED.CountryId VALUES (?, " + db::nlit(nameEn) + ", " +
                    db::nlit(nameAr) + ", " + db::nlit(region) + ", ?)");
  q.s(code).i(active ? 1 : 0);
  return firstId(q);
}

bool updateCountry(nanodbc::connection& conn, int id, const std::string& nameEn, const std::string& nameAr, const std::string& region, bool active) {
  Query q(conn, "UPDATE dbo.Countries SET NameEn = " + db::nlit(nameEn) + ", NameAr = " + db::nlit(nameAr) + ", Region = " + db::nlit(region) +
                    ", IsActive = ? WHERE CountryId = ?");
  q.i(active ? 1 : 0).i(id);
  return q.run().affected_rows() > 0;
}

bool deleteCountry(nanodbc::connection& conn, int id) {
  Query q(conn, "DELETE FROM dbo.Countries WHERE CountryId = ?");
  q.i(id);
  return q.run().affected_rows() > 0;
}

// ------------------------------------------------------------------ visas
json adminVisas(nanodbc::connection& conn, int countryId, int visaTypeId) {
  std::string where = " WHERE 1 = 1";
  if (countryId > 0) where += " AND v.CountryId = " + std::to_string(countryId);
  if (visaTypeId > 0) where += " AND v.VisaTypeId = " + std::to_string(visaTypeId);
  Query q(conn, "SELECT v.VisaId, v.CountryId, c.Code, " + N("c.NameEn") + ", " + N("c.NameAr") + ", v.VisaTypeId, t.Code, " + N("t.NameEn") + ", " +
                    N("t.NameAr") + ", CAST(v.Fee AS FLOAT), v.Currency, v.ProcessingDays, v.ValidityDays, v.MaxStayDays, v.IsActive, "
                    "(SELECT COUNT(*) FROM dbo.RequiredDocuments d WHERE d.VisaId = v.VisaId) FROM dbo.Visas v "
                    "JOIN dbo.Countries c ON c.CountryId = v.CountryId JOIN dbo.VisaTypes t ON t.VisaTypeId = v.VisaTypeId" +
                    where + " ORDER BY c.NameEn, t.VisaTypeId");
  return db::queryJson(q, "i:id,i:countryId,s:countryCode,n:countryNameEn,n:countryNameAr,i:visaTypeId,s:typeCode,n:typeNameEn,n:typeNameAr,"
                          "d:fee,s:currency,i:processingDays,i:validityDays,i:maxStayDays,b:isActive,i:documentCount");
}

int insertVisa(nanodbc::connection& conn, int countryId, int visaTypeId, double fee, const std::string& currency, int processingDays,
               int validityDays, int maxStayDays, bool active) {
  Query q(conn, "INSERT INTO dbo.Visas (CountryId, VisaTypeId, Fee, Currency, ProcessingDays, ValidityDays, MaxStayDays, IsActive) "
                "OUTPUT INSERTED.VisaId VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
  q.i(countryId).i(visaTypeId).d(fee).s(currency).i(processingDays).i(validityDays).i(maxStayDays).i(active ? 1 : 0);
  return firstId(q);
}

bool updateVisa(nanodbc::connection& conn, int id, double fee, const std::string& currency, int processingDays, int validityDays,
                int maxStayDays, bool active) {
  Query q(conn, "UPDATE dbo.Visas SET Fee = ?, Currency = ?, ProcessingDays = ?, ValidityDays = ?, MaxStayDays = ?, IsActive = ? WHERE VisaId = ?");
  q.d(fee).s(currency).i(processingDays).i(validityDays).i(maxStayDays).i(active ? 1 : 0).i(id);
  return q.run().affected_rows() > 0;
}

bool deleteVisa(nanodbc::connection& conn, int id) {
  Query q(conn, "DELETE FROM dbo.Visas WHERE VisaId = ?");
  q.i(id);
  return q.run().affected_rows() > 0;
}

json visaDocuments(nanodbc::connection& conn, int visaId) {
  Query q(conn, "SELECT DocId, " + N("NameEn") + ", " + N("NameAr") + ", IsMandatory FROM dbo.RequiredDocuments WHERE VisaId = ? ORDER BY IsMandatory DESC, DocId");
  q.i(visaId);
  return db::queryJson(q, "i:id,n:nameEn,n:nameAr,b:mandatory");
}

int insertDocument(nanodbc::connection& conn, int visaId, const std::string& nameEn, const std::string& nameAr, bool mandatory) {
  Query q(conn, "INSERT INTO dbo.RequiredDocuments (VisaId, NameEn, NameAr, IsMandatory) OUTPUT INSERTED.DocId VALUES (?, " + db::nlit(nameEn) + ", " +
                    db::nlit(nameAr) + ", ?)");
  q.i(visaId).i(mandatory ? 1 : 0);
  return firstId(q);
}

bool updateDocument(nanodbc::connection& conn, int id, const std::string& nameEn, const std::string& nameAr, bool mandatory) {
  Query q(conn, "UPDATE dbo.RequiredDocuments SET NameEn = " + db::nlit(nameEn) + ", NameAr = " + db::nlit(nameAr) + ", IsMandatory = ? WHERE DocId = ?");
  q.i(mandatory ? 1 : 0).i(id);
  return q.run().affected_rows() > 0;
}

bool deleteDocument(nanodbc::connection& conn, int id) {
  Query q(conn, "DELETE FROM dbo.RequiredDocuments WHERE DocId = ?");
  q.i(id);
  return q.run().affected_rows() > 0;
}

// ------------------------------------------------------------------ centers and the graph
json adminCenters(nanodbc::connection& conn) {
  Query q(conn, "SELECT c.CenterId, c.Code, c.CityId, " + N("ci.NameEn") + ", " + N("ci.NameAr") + ", " + N("c.NameEn") + ", " + N("c.NameAr") + ", " +
                    N("c.Address") + ", CAST(c.Latitude AS FLOAT), CAST(c.Longitude AS FLOAT), c.Phone, c.IsActive, "
                    "(SELECT COUNT(*) FROM dbo.CenterConnections e WHERE e.FromCenterId = c.CenterId OR e.ToCenterId = c.CenterId), "
                    "(SELECT COUNT(*) FROM dbo.Slots s WHERE s.CenterId = c.CenterId) FROM dbo.Centers c JOIN dbo.Cities ci ON ci.CityId = c.CityId ORDER BY c.CenterId");
  return db::queryJson(q, "i:id,s:code,i:cityId,n:cityNameEn,n:cityNameAr,n:nameEn,n:nameAr,n:address,d:latitude,d:longitude,s:phone,b:isActive,i:connectionCount,i:slotCount");
}

json centerServices(nanodbc::connection& conn) {
  Query q(conn, "SELECT CenterId, VisaTypeId FROM dbo.CenterVisaServices ORDER BY CenterId, VisaTypeId");
  return db::queryJson(q, "i:centerId,i:visaTypeId");
}

int insertCenter(nanodbc::connection& conn, const std::string& code, int cityId, const std::string& nameEn, const std::string& nameAr,
                 const std::string& address, double lat, double lon, const std::string& phone, bool active) {
  Query q(conn, "INSERT INTO dbo.Centers (Code, CityId, NameEn, NameAr, Address, Latitude, Longitude, Phone, IsActive) OUTPUT INSERTED.CenterId "
                "VALUES (?, ?, " + db::nlit(nameEn) + ", " + db::nlit(nameAr) + ", " + db::nlitOrNull(address) + ", ?, ?, ?, ?)");
  q.s(code).i(cityId).d(lat).d(lon);
  if (phone.empty()) q.null(); else q.s(phone);
  q.i(active ? 1 : 0);
  return firstId(q);
}

bool updateCenter(nanodbc::connection& conn, int id, int cityId, const std::string& nameEn, const std::string& nameAr, const std::string& address,
                  double lat, double lon, const std::string& phone, bool active) {
  Query q(conn, "UPDATE dbo.Centers SET CityId = ?, NameEn = " + db::nlit(nameEn) + ", NameAr = " + db::nlit(nameAr) + ", Address = " + db::nlitOrNull(address) +
                    ", Latitude = ?, Longitude = ?, Phone = ?, IsActive = ? WHERE CenterId = ?");
  q.i(cityId).d(lat).d(lon);
  if (phone.empty()) q.null(); else q.s(phone);
  q.i(active ? 1 : 0).i(id);
  return q.run().affected_rows() > 0;
}

bool deleteCenter(nanodbc::connection& conn, int id) {
  Query svc(conn, "DELETE FROM dbo.CenterVisaServices WHERE CenterId = ?");
  svc.i(id);
  svc.run();
  Query q(conn, "DELETE FROM dbo.Centers WHERE CenterId = ?");
  q.i(id);
  return q.run().affected_rows() > 0;
}

void replaceCenterServices(nanodbc::connection& conn, int centerId, const std::vector<int>& visaTypeIds) {
  Query del(conn, "DELETE FROM dbo.CenterVisaServices WHERE CenterId = ?");
  del.i(centerId);
  del.run();
  for (int typeId : visaTypeIds) {
    Query ins(conn, "INSERT INTO dbo.CenterVisaServices (CenterId, VisaTypeId) VALUES (?, ?)");
    ins.i(centerId).i(typeId);
    ins.run();
  }
}

json adminConnections(nanodbc::connection& conn) {
  Query q(conn, "SELECT e.ConnectionId, e.FromCenterId, a.Code, e.ToCenterId, b.Code, e.TravelMinutes FROM dbo.CenterConnections e "
                "JOIN dbo.Centers a ON a.CenterId = e.FromCenterId JOIN dbo.Centers b ON b.CenterId = e.ToCenterId ORDER BY a.Code, b.Code");
  return db::queryJson(q, "i:id,i:fromCenterId,s:fromCode,i:toCenterId,s:toCode,i:minutes");
}

int insertConnection(nanodbc::connection& conn, int fromId, int toId, int minutes) {
  Query q(conn, "INSERT INTO dbo.CenterConnections (FromCenterId, ToCenterId, TravelMinutes) OUTPUT INSERTED.ConnectionId VALUES (?, ?, ?)");
  q.i(fromId).i(toId).i(minutes);
  return firstId(q);
}

bool updateConnection(nanodbc::connection& conn, int id, int minutes) {
  Query q(conn, "UPDATE dbo.CenterConnections SET TravelMinutes = ? WHERE ConnectionId = ?");
  q.i(minutes).i(id);
  return q.run().affected_rows() > 0;
}

bool deleteConnection(nanodbc::connection& conn, int id) {
  Query q(conn, "DELETE FROM dbo.CenterConnections WHERE ConnectionId = ?");
  q.i(id);
  return q.run().affected_rows() > 0;
}

// ------------------------------------------------------------------ slots
json adminSlots(nanodbc::connection& conn, int centerId, int visaTypeId, const std::string& from, const std::string& to, int limit) {
  if (limit < 1) limit = 1;
  if (limit > 1000) limit = 1000;
  std::string where = " WHERE 1 = 1";
  if (centerId > 0) where += " AND s.CenterId = " + std::to_string(centerId);
  if (visaTypeId > 0) where += " AND s.VisaTypeId = " + std::to_string(visaTypeId);
  if (!from.empty()) where += " AND s.SlotDate >= " + dateLit(from);
  if (!to.empty()) where += " AND s.SlotDate <= " + dateLit(to);
  Query q(conn, "SELECT TOP (" + std::to_string(limit) + ") s.SlotId, s.CenterId, c.Code, s.VisaTypeId, t.Code, CONVERT(VARCHAR(10), s.SlotDate, 23), "
                    "CONVERT(VARCHAR(5), s.SlotTime, 108), s.Capacity, s.BookedCount FROM dbo.Slots s JOIN dbo.Centers c ON c.CenterId = s.CenterId "
                    "JOIN dbo.VisaTypes t ON t.VisaTypeId = s.VisaTypeId" + where + " ORDER BY s.SlotDate, s.SlotTime, c.Code, t.VisaTypeId");
  return db::queryJson(q, "i:id,i:centerId,s:centerCode,i:visaTypeId,s:typeCode,s:date,s:time,i:capacity,i:booked");
}

std::optional<json> adminSlotById(nanodbc::connection& conn, int id) {
  Query q(conn, "SELECT s.SlotId, s.CenterId, c.Code, s.VisaTypeId, t.Code, CONVERT(VARCHAR(10), s.SlotDate, 23), CONVERT(VARCHAR(5), s.SlotTime, 108), "
                "s.Capacity, s.BookedCount FROM dbo.Slots s JOIN dbo.Centers c ON c.CenterId = s.CenterId JOIN dbo.VisaTypes t ON t.VisaTypeId = s.VisaTypeId "
                "WHERE s.SlotId = ?");
  q.i(id);
  const json rows = db::queryJson(q, "i:id,i:centerId,s:centerCode,i:visaTypeId,s:typeCode,s:date,s:time,i:capacity,i:booked");
  if (!rows.is_array() || rows.empty()) return std::nullopt;
  return rows.at(0);
}

bool centerServesType(nanodbc::connection& conn, int centerId, int visaTypeId) {
  Query q(conn, "SELECT 1 FROM dbo.CenterVisaServices WHERE CenterId = ? AND VisaTypeId = ?");
  q.i(centerId).i(visaTypeId);
  return q.run().next();
}

// One statement per chunk. Dates and times were validated (digits only), ids and capacity are integers.
int insertSlotsIfMissing(nanodbc::connection& conn, int centerId, int visaTypeId, int capacity,
                         const std::vector<std::pair<std::string, std::string>>& dateTimes) {
  const std::string c = std::to_string(centerId), t = std::to_string(visaTypeId), cap = std::to_string(capacity);
  int created = 0;
  for (std::size_t start = 0; start < dateTimes.size(); start += 400) {
    std::string values;
    for (std::size_t i = start; i < dateTimes.size() && i < start + 400; ++i) {
      if (!validation::parseDate(dateTimes[i].first) || dateTimes[i].second.size() != 5) throw std::invalid_argument("invalid slot");
      values += std::string(values.empty() ? "" : ", ") + "(" + dateLit(dateTimes[i].first) + ", CAST('" + dateTimes[i].second + ":00' AS TIME(0)))";
    }
    Query q(conn, "INSERT INTO dbo.Slots (CenterId, VisaTypeId, SlotDate, SlotTime, Capacity) SELECT " + c + ", " + t + ", v.d, v.tm, " + cap +
                      " FROM (VALUES " + values + ") AS v (d, tm) WHERE NOT EXISTS (SELECT 1 FROM dbo.Slots s WHERE s.CenterId = " + c +
                      " AND s.VisaTypeId = " + t + " AND s.SlotDate = v.d AND s.SlotTime = v.tm)");
    created += static_cast<int>(q.run().affected_rows());
  }
  return created;
}

bool updateSlotCapacity(nanodbc::connection& conn, int id, int capacity) {
  Query q(conn, "UPDATE dbo.Slots SET Capacity = ? WHERE SlotId = ? AND BookedCount <= ?");
  q.i(capacity).i(id).i(capacity);
  return q.run().affected_rows() > 0;
}

bool deleteEmptySlot(nanodbc::connection& conn, int id) {
  Query q(conn, "DELETE FROM dbo.Slots WHERE SlotId = ? AND BookedCount = 0");
  q.i(id);
  return q.run().affected_rows() > 0;
}

// ------------------------------------------------------------------ users
json adminUsers(nanodbc::connection& conn) {
  Query q(conn, "SELECT u.UserId, " + N("u.FullName") + ", u.Email, u.Role, u.Phone, u.IsActive, CONVERT(VARCHAR(19), u.CreatedAt, 126), "
                    "(SELECT COUNT(*) FROM dbo.Bookings b WHERE b.UserId = u.UserId) FROM dbo.Users u ORDER BY u.UserId");
  return db::queryJson(q, "i:id,n:fullName,s:email,s:role,s:phone,b:isActive,s:createdAt,i:bookingCount");
}

int insertStaffUser(nanodbc::connection& conn, const NewUser& u, const std::string& role) {
  Query q(conn, "INSERT INTO dbo.Users (FullName, Email, PasswordHash, Role, Phone, PreferredLanguage) OUTPUT INSERTED.UserId VALUES (" + db::nlit(u.fullName) +
                    ", ?, ?, ?, ?, ?)");
  q.s(u.email).s(u.passwordHash).s(role);
  if (u.phone.empty()) q.null(); else q.s(u.phone);
  q.s(u.language);
  const int id = firstId(q);
  if (role == "Agent") {
    Query av(conn, "INSERT INTO dbo.AgentAvailability (AgentId, IsOnline) VALUES (?, 0)");
    av.i(id);
    av.run();
  }
  return id;
}

bool setUserActive(nanodbc::connection& conn, int id, bool active) {
  Query q(conn, "UPDATE dbo.Users SET IsActive = ? WHERE UserId = ? AND Role <> 'Admin'");
  q.i(active ? 1 : 0).i(id);
  return q.run().affected_rows() > 0;
}

// ------------------------------------------------------------------ audit log
void insertAudit(nanodbc::connection& conn, int userId, const std::string& action, const std::string& entityType, const std::string& entityId,
                 const std::string& details, const std::string& ip) {
  Query q(conn, "INSERT INTO dbo.AuditLog (UserId, ActionType, EntityType, EntityId, Details, IpAddress) VALUES (?, ?, ?, ?, " + db::nlitOrNull(details) + ", ?)");
  q.i(userId).s(action).s(entityType);
  if (entityId.empty()) q.null(); else q.s(entityId);
  if (ip.empty()) q.null(); else q.s(ip);
  q.run();
}

json auditLog(nanodbc::connection& conn, int limit) {
  if (limit < 1) limit = 1;
  if (limit > 500) limit = 500;
  Query q(conn, "SELECT TOP (" + std::to_string(limit) + ") a.AuditId, a.UserId, " + N("u.FullName") + ", a.ActionType, a.EntityType, a.EntityId, " +
                    N("a.Details") + ", a.IpAddress, CONVERT(VARCHAR(19), a.CreatedAt, 126) FROM dbo.AuditLog a LEFT JOIN dbo.Users u ON u.UserId = a.UserId "
                    "ORDER BY a.AuditId DESC");
  return db::queryJson(q, "i:id,i:userId,n:adminName,s:action,s:entityType,s:entityId,n:details,s:ip,s:createdAt");
}

}  // namespace repo
