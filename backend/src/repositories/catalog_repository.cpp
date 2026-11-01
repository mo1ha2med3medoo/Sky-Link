#include <functional>
#include <stdexcept>

#include "db/query.hpp"
#include "repositories/repositories.hpp"

namespace repo {
namespace {

using db::nvarcharOut;
using db::Query;

std::string N(const std::string& expr) { return nvarcharOut(expr); }

bool allDigits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s)
    if (c < '0' || c > '9') return false;
  return true;
}

User mapUser(nanodbc::result& r) {
  User u;
  u.id = db::num(r, 0);
  u.fullName = db::ntext(r, 1);
  u.email = db::str(r, 2);
  u.passwordHash = db::str(r, 3);
  u.role = db::str(r, 4);
  u.phone = db::str(r, 5);
  u.gender = db::str(r, 6);
  u.cityId = db::num(r, 7);
  u.language = db::str(r, 8);
  u.active = db::num(r, 9) != 0;
  return u;
}

std::string userSelect() {
  return "SELECT UserId, " + N("FullName") +
         ", Email, PasswordHash, Role, Phone, Gender, CityId, PreferredLanguage, IsActive FROM dbo.Users";
}

std::string visaSelect() {
  return "SELECT v.VisaId, c.CountryId, c.Code, " + N("c.NameEn") + ", " + N("c.NameAr") + ", t.VisaTypeId, t.Code, " +
         N("t.NameEn") + ", " + N("t.NameAr") +
         ", CAST(v.Fee AS FLOAT), v.Currency, v.ProcessingDays, v.ValidityDays, v.MaxStayDays "
         "FROM dbo.Visas v JOIN dbo.Countries c ON c.CountryId = v.CountryId "
         "JOIN dbo.VisaTypes t ON t.VisaTypeId = v.VisaTypeId";
}

VisaRow mapVisa(nanodbc::result& r) {
  VisaRow v;
  v.id = db::num(r, 0);
  v.countryId = db::num(r, 1);
  v.countryCode = db::str(r, 2);
  v.countryNameEn = db::ntext(r, 3);
  v.countryNameAr = db::ntext(r, 4);
  v.typeId = db::num(r, 5);
  v.typeCode = db::str(r, 6);
  v.typeNameEn = db::ntext(r, 7);
  v.typeNameAr = db::ntext(r, 8);
  v.fee = db::dbl(r, 9);
  v.currency = db::str(r, 10);
  v.processingDays = db::num(r, 11);
  v.validityDays = db::num(r, 12);
  v.maxStayDays = db::num(r, 13);
  return v;
}

SlotRow mapSlot(nanodbc::result& r) {
  SlotRow s;
  s.id = db::num(r, 0);
  s.centerId = db::num(r, 1);
  s.visaTypeId = db::num(r, 2);
  s.date = db::str(r, 3);
  s.time = db::str(r, 4);
  s.capacity = db::num(r, 5);
  s.booked = db::num(r, 6);
  return s;
}

const char* kSlotCols =
    "SlotId, CenterId, VisaTypeId, CONVERT(VARCHAR(10), SlotDate, 23), CONVERT(VARCHAR(8), SlotTime, 108), "
    "Capacity, BookedCount";

}  // namespace

DbNow now(nanodbc::connection& conn) {
  Query q(conn, "SELECT CONVERT(VARCHAR(10), GETDATE(), 23), CONVERT(VARCHAR(8), GETDATE(), 108)");
  auto r = q.run();
  DbNow n;
  if (r.next()) {
    n.date = db::str(r, 0);
    n.time = db::str(r, 1);
  }
  return n;
}

// ------------------------------------------------------------------ users
std::optional<User> userByEmail(nanodbc::connection& conn, const std::string& email) {
  Query q(conn, userSelect() + " WHERE Email = ?");
  q.s(email);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  return mapUser(r);
}

std::optional<User> userById(nanodbc::connection& conn, int id) {
  Query q(conn, userSelect() + " WHERE UserId = ?");
  q.i(id);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  return mapUser(r);
}

int insertUser(nanodbc::connection& conn, const NewUser& u) {
  Query q(conn,
          "INSERT INTO dbo.Users (FullName, Email, PasswordHash, Role, Phone, Gender, CityId, PreferredLanguage) "
          "OUTPUT INSERTED.UserId VALUES (" + db::nlit(u.fullName) + ", ?, ?, 'User', ?, ?, ?, ?)");
  q.s(u.email).s(u.passwordHash);
  if (u.phone.empty()) q.null(); else q.s(u.phone);
  if (u.gender.empty()) q.null(); else q.s(u.gender);
  if (u.cityId == 0) q.null(); else q.i(u.cityId);
  q.s(u.language);
  auto r = q.run();
  if (!r.next()) throw std::runtime_error("insert user returned no id");
  return r.get<int>(0);
}

bool cityExists(nanodbc::connection& conn, int cityId) {
  Query q(conn, "SELECT 1 FROM dbo.Cities WHERE CityId = ?");
  q.i(cityId);
  return q.run().next();
}

// ------------------------------------------------------------------ catalog
std::vector<Country> countries(nanodbc::connection& conn) {
  Query q(conn, "SELECT CountryId, Code, " + N("NameEn") + ", " + N("NameAr") + ", " + N("Region") +
                    " FROM dbo.Countries WHERE IsActive = 1 ORDER BY NameEn");
  auto r = q.run();
  std::vector<Country> out;
  while (r.next()) {
    Country c;
    c.id = db::num(r, 0);
    c.code = db::str(r, 1);
    c.nameEn = db::ntext(r, 2);
    c.nameAr = db::ntext(r, 3);
    c.region = db::ntext(r, 4);
    out.push_back(c);
  }
  return out;
}

std::vector<VisaType> visaTypes(nanodbc::connection& conn) {
  Query q(conn, "SELECT VisaTypeId, Code, " + N("NameEn") + ", " + N("NameAr") + ", " + N("DescriptionEn") +
                    " FROM dbo.VisaTypes ORDER BY VisaTypeId");
  auto r = q.run();
  std::vector<VisaType> out;
  while (r.next()) {
    VisaType t;
    t.id = db::num(r, 0);
    t.code = db::str(r, 1);
    t.nameEn = db::ntext(r, 2);
    t.nameAr = db::ntext(r, 3);
    t.description = db::ntext(r, 4);
    out.push_back(t);
  }
  return out;
}

std::vector<City> cities(nanodbc::connection& conn) {
  Query q(conn, "SELECT CityId, " + N("NameEn") + ", " + N("NameAr") +
                    ", CountryCode, CAST(Latitude AS FLOAT), CAST(Longitude AS FLOAT) FROM dbo.Cities ORDER BY NameEn");
  auto r = q.run();
  std::vector<City> out;
  while (r.next()) {
    City c;
    c.id = db::num(r, 0);
    c.nameEn = db::ntext(r, 1);
    c.nameAr = db::ntext(r, 2);
    c.countryCode = db::str(r, 3);
    c.latitude = db::dbl(r, 4);
    c.longitude = db::dbl(r, 5);
    out.push_back(c);
  }
  return out;
}

std::vector<Center> centers(nanodbc::connection& conn) {
  Query q(conn, "SELECT CenterId, Code, CityId, " + N("NameEn") + ", " + N("NameAr") + ", " + N("Address") +
                    ", CAST(Latitude AS FLOAT), CAST(Longitude AS FLOAT), Phone "
                    "FROM dbo.Centers WHERE IsActive = 1 ORDER BY CenterId");
  auto r = q.run();
  std::vector<Center> out;
  while (r.next()) {
    Center c;
    c.id = db::num(r, 0);
    c.code = db::str(r, 1);
    c.cityId = db::num(r, 2);
    c.nameEn = db::ntext(r, 3);
    c.nameAr = db::ntext(r, 4);
    c.address = db::ntext(r, 5);
    c.latitude = db::dbl(r, 6);
    c.longitude = db::dbl(r, 7);
    c.phone = db::str(r, 8);
    out.push_back(c);
  }
  return out;
}

std::vector<ConnectionRow> connections(nanodbc::connection& conn) {
  Query q(conn, "SELECT FromCenterId, ToCenterId, TravelMinutes FROM dbo.CenterConnections");
  auto r = q.run();
  std::vector<ConnectionRow> out;
  while (r.next()) out.push_back({db::num(r, 0), db::num(r, 1), db::num(r, 2)});
  return out;
}

std::vector<VisaRow> visas(nanodbc::connection& conn, const VisaFilter& f) {
  std::string where = " WHERE v.IsActive = 1 AND c.IsActive = 1";
  std::vector<std::function<void(Query&)>> binds;
  auto add = [&](const std::string& cond, std::function<void(Query&)> bind) {
    where += " AND " + cond;
    binds.push_back(std::move(bind));
  };

  if (!f.country.empty()) {
    if (allDigits(f.country)) {
      if (f.country.size() > 9) return {};
      const int id = std::stoi(f.country);
      add("c.CountryId = ?", [id](Query& q) { q.i(id); });
    } else {
      const std::string code = f.country;
      add("c.Code = ?", [code](Query& q) { q.s(code); });
    }
  }
  if (!f.type.empty()) {
    if (allDigits(f.type)) {
      if (f.type.size() > 9) return {};
      const int id = std::stoi(f.type);
      add("t.VisaTypeId = ?", [id](Query& q) { q.i(id); });
    } else {
      const std::string code = f.type;
      add("t.Code = ?", [code](Query& q) { q.s(code); });
    }
  }
  if (f.restrictCountryIds) {
    if (f.countryIds.empty()) return {};
    std::string list;
    for (int id : f.countryIds) list += (list.empty() ? "" : ",") + std::to_string(id);  // ints only
    where += " AND c.CountryId IN (" + list + ")";
  }
  if (f.hasMaxFee) {
    const double fee = f.maxFee;
    add("v.Fee <= ?", [fee](Query& q) { q.d(fee); });
  }
  if (f.hasMaxDays) {
    const int days = f.maxProcessingDays;
    add("v.ProcessingDays <= ?", [days](Query& q) { q.i(days); });
  }

  Query q(conn, visaSelect() + where);
  for (auto& b : binds) b(q);
  auto r = q.run();
  std::vector<VisaRow> out;
  while (r.next()) out.push_back(mapVisa(r));
  return out;
}

std::optional<VisaRow> visaById(nanodbc::connection& conn, int id) {
  Query q(conn, visaSelect() + " WHERE v.VisaId = ? AND v.IsActive = 1 AND c.IsActive = 1");
  q.i(id);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  return mapVisa(r);
}

std::vector<RequiredDoc> requiredDocs(nanodbc::connection& conn, int visaId) {
  Query q(conn, "SELECT DocId, " + N("NameEn") + ", " + N("NameAr") +
                    ", IsMandatory FROM dbo.RequiredDocuments WHERE VisaId = ? ORDER BY IsMandatory DESC, DocId");
  q.i(visaId);
  auto r = q.run();
  std::vector<RequiredDoc> out;
  while (r.next()) {
    RequiredDoc d;
    d.id = db::num(r, 0);
    d.nameEn = db::ntext(r, 1);
    d.nameAr = db::ntext(r, 2);
    d.mandatory = db::num(r, 3) != 0;
    out.push_back(d);
  }
  return out;
}

// ------------------------------------------------------------------ slots
std::vector<SlotRow> freeSlotsForType(nanodbc::connection& conn, int visaTypeId) {
  Query q(conn, std::string("SELECT ") + kSlotCols +
                    " FROM dbo.Slots WHERE VisaTypeId = ? AND BookedCount < Capacity ORDER BY CenterId, SlotDate, SlotTime");
  q.i(visaTypeId);
  auto r = q.run();
  std::vector<SlotRow> out;
  while (r.next()) out.push_back(mapSlot(r));
  return out;
}

std::vector<SlotRow> upcomingFreeSlots(nanodbc::connection& conn, int centerId, int visaTypeId, int limit) {
  if (limit < 1) limit = 1;
  if (limit > 100) limit = 100;
  Query q(conn, "SELECT TOP (" + std::to_string(limit) + ") " + kSlotCols +
                    " FROM dbo.Slots WHERE CenterId = ? AND VisaTypeId = ? AND BookedCount < Capacity "
                    "AND (SlotDate > CAST(GETDATE() AS DATE) OR (SlotDate = CAST(GETDATE() AS DATE) "
                    "AND SlotTime > CAST(GETDATE() AS TIME(0)))) ORDER BY SlotDate, SlotTime");
  q.i(centerId).i(visaTypeId);
  auto r = q.run();
  std::vector<SlotRow> out;
  while (r.next()) out.push_back(mapSlot(r));
  return out;
}

std::optional<SlotLock> lockSlot(nanodbc::connection& conn, int slotId) {
  Query q(conn,
          "SELECT SlotId, CenterId, VisaTypeId, Capacity, BookedCount, CONVERT(VARCHAR(10), SlotDate, 23), "
          "CONVERT(VARCHAR(8), SlotTime, 108), "
          "CASE WHEN SlotDate > CAST(GETDATE() AS DATE) OR (SlotDate = CAST(GETDATE() AS DATE) "
          "AND SlotTime > CAST(GETDATE() AS TIME(0))) THEN 1 ELSE 0 END "
          "FROM dbo.Slots WITH (UPDLOCK, HOLDLOCK) WHERE SlotId = ?");
  q.i(slotId);
  auto r = q.run();
  if (!r.next()) return std::nullopt;
  SlotLock s;
  s.id = db::num(r, 0);
  s.centerId = db::num(r, 1);
  s.visaTypeId = db::num(r, 2);
  s.capacity = db::num(r, 3);
  s.booked = db::num(r, 4);
  s.date = db::str(r, 5);
  s.time = db::str(r, 6);
  s.inFuture = db::num(r, 7) != 0;
  return s;
}

void adjustBooked(nanodbc::connection& conn, int slotId, int delta) {
  const std::string d = std::to_string(delta);  // small integer chosen by our code
  Query q(conn, "UPDATE dbo.Slots SET BookedCount = BookedCount + (" + d + ") WHERE SlotId = ? AND "
                    "BookedCount + (" + d + ") >= 0 AND BookedCount + (" + d + ") <= Capacity");
  q.i(slotId);
  auto r = q.run();
  if (r.affected_rows() != 1) throw std::runtime_error("slot counter update was rejected");
}

void releaseSlot(nanodbc::connection& conn, int slotId) {
  Query q(conn, "UPDATE dbo.Slots SET BookedCount = CASE WHEN BookedCount > 0 THEN BookedCount - 1 ELSE 0 END "
                "WHERE SlotId = ?");
  q.i(slotId);
  q.run();
}

}  // namespace repo
