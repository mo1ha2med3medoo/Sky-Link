#include "services/admin_service.hpp"

#include <iomanip>
#include <sstream>
#include <unordered_map>

#include "algorithms/graph.hpp"
#include "core/api_error.hpp"
#include "core/crypto.hpp"
#include "core/json_util.hpp"
#include "core/logger.hpp"
#include "core/validation.hpp"
#include "core/validation_error.hpp"
#include "models/json_io.hpp"
#include "repositories/admin_repository.hpp"
#include "repositories/repositories.hpp"
#include "services/csv.hpp"
#include "services/slot_generator.hpp"
#include "services/status_rules.hpp"

namespace {

using nlohmann::json;
using validation::Validator;

[[noreturn]] void translateDbError(const std::exception& e) {
  const std::string m = e.what();
  if (m.find("REFERENCE constraint") != std::string::npos)
    throw ApiError(409, "IN_USE", "This item is used by other data and cannot be deleted. Deactivate it instead.");
  if (m.find("UNIQUE KEY constraint") != std::string::npos || m.find("duplicate key") != std::string::npos)
    throw ApiError(409, "DUPLICATE", "An item with the same values already exists");
  if (m.find("FOREIGN KEY constraint") != std::string::npos) throw ApiError(400, "VALIDATION_ERROR", "A referenced item does not exist");
  if (m.find("CHECK constraint") != std::string::npos) throw ApiError(400, "VALIDATION_ERROR", "A value is outside the allowed range");
  throw;  // not a data problem: let the controller log it as an internal error
}

json findById(const json& rows, int id) {
  if (rows.is_array())
    for (const auto& r : rows)
      if (r["id"].get<int>() == id) return r;
  return json(nullptr);
}

template <class T>
void changed(json& details, const char* key, const T& from, const T& to) {
  if (!(from == to)) {
    json c;
    c["from"] = from;
    c["to"] = to;
    details[key] = c;
  }
}

void audit(nanodbc::connection& conn, const AuditCtx& ac, const std::string& action, const std::string& entityType, const std::string& entityId,
           const json& details) {
  std::string text = details.dump();
  if (text.size() > 1500) text = text.substr(0, 1500);
  repo::insertAudit(conn, ac.adminId, action, entityType, entityId, text, ac.ip);
}

// --- field readers: keep the current value when the field is absent, add an error when it is invalid ---
void readLabel(const json& body, const char* key, std::size_t minChars, std::size_t maxChars, Validator& v, std::string& out, bool required) {
  if (!jsonHas(body, key)) {
    if (required) v.add(key, std::string(key) + " is required");
    return;
  }
  const std::string s = validation::trim(jsonString(body, key));
  if (!validation::isValidLabel(s, minChars, maxChars)) v.add(key, std::string(key) + " must be " + std::to_string(minChars) + "-" + std::to_string(maxChars) + " characters");
  else out = s;
}

void readInt(const json& body, const char* key, long long lo, long long hi, Validator& v, long long& out, bool required) {
  bool bad = false;
  const auto x = jsonInteger(body, key, bad);
  if (bad || (!x && required) || (x && (*x < lo || *x > hi))) {
    v.add(key, std::string(key) + " must be a whole number from " + std::to_string(lo) + " to " + std::to_string(hi));
    return;
  }
  if (x) out = *x;
}

void readNumber(const json& body, const char* key, double lo, double hi, Validator& v, double& out, bool required) {
  bool bad = false;
  const auto x = jsonNumber(body, key, bad);
  if (bad || (!x && required) || (x && (*x < lo || *x > hi))) {
    v.add(key, std::string(key) + " must be a number from " + std::to_string(static_cast<long long>(lo)) + " to " + std::to_string(static_cast<long long>(hi)));
    return;
  }
  if (x) out = *x;
}

void readBool(const json& body, const char* key, Validator& v, bool& out) {
  bool bad = false;
  const auto x = jsonBool(body, key, bad);
  if (bad) v.add(key, std::string(key) + " must be true or false");
  else if (x) out = *x;
}

bool allLetters(const std::string& s) {
  for (char c : s)
    if (!(c >= 'A' && c <= 'Z')) return false;
  return !s.empty();
}

std::string money2(double v) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(2) << v;
  return out.str();
}

}  // namespace

template <class F>
json AdminService::tx(F&& work) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  nanodbc::transaction txn(conn);  // rolled back automatically unless commit() is reached
  try {
    json out = work(conn);
    txn.commit();
    return out;
  } catch (const ApiError&) {
    throw;
  } catch (const std::exception& e) {
    translateDbError(e);
  }
}

void AdminService::refreshCaches() {
  try {
    catalog_.reload();
    appointments_.reloadGraph();
  } catch (const std::exception& e) {
    logx::warn(std::string("cache reload after an admin change failed: ") + e.what());
  }
}

// ------------------------------------------------------------------ dashboard
json AdminService::stats() {
  auto lease = pool_.acquire();
  return repo::adminStats(lease.conn());
}

// ------------------------------------------------------------------ applications
json AdminService::bookings(const BookingQuery& query, int limit, int offset) {
  std::vector<AdminBookingRow> rows;
  {
    auto lease = pool_.acquire();
    rows = repo::adminBookingRows(lease.conn(), 5000);
  }
  const std::vector<AdminBookingRow> selected = selectBookings(rows, query);
  json items = json::array();
  for (std::size_t i = static_cast<std::size_t>(offset < 0 ? 0 : offset); i < selected.size() && items.size() < static_cast<std::size_t>(limit); ++i)
    items.push_back(jsonio::adminBookingJson(selected[i]));
  json out;
  out["total"] = selected.size();
  out["items"] = items;
  return out;
}

std::string AdminService::bookingsCsv(const BookingQuery& query) {
  std::vector<AdminBookingRow> rows;
  {
    auto lease = pool_.acquire();
    rows = repo::adminBookingRows(lease.conn(), 5000);
  }
  std::string out = csv::bom();
  out += csv::line({"Reference", "Status", "Applicant", "Passport", "User e-mail", "Country", "Visa type", "Center", "Appointment date",
                    "Appointment time", "Fee", "Currency", "Created (UTC)"});
  for (const AdminBookingRow& r : selectBookings(rows, query))
    out += csv::line({r.reference, r.status, r.applicantName, r.passport, r.userEmail, r.countryNameEn, r.typeNameEn, r.centerNameEn,
                      r.appointmentDate, r.appointmentTime.substr(0, 5), money2(r.fee), r.currency, r.createdAt});
  return out;
}

std::string AdminService::paymentsCsv() {
  json rows;
  {
    auto lease = pool_.acquire();
    rows = repo::paymentRowsForExport(lease.conn());
  }
  std::string out = csv::bom();
  out += csv::line({"Payment id", "Booking reference", "Amount", "Currency", "Card (last 4)", "Status", "Failure reason", "Created (UTC)"});
  for (const auto& r : rows)
    out += csv::line({std::to_string(r["id"].get<int>()), r["reference"].get<std::string>(), money2(r["amount"].get<double>()),
                      r["currency"].get<std::string>(), r["cardLast4"].get<std::string>(), r["status"].get<std::string>(),
                      r["failureReason"].get<std::string>(), r["createdAt"].get<std::string>()});
  return out;
}

json AdminService::bookingDetail(int bookingId, int adminId) {
  json out = bookings_.get(bookingId, adminId, "Admin");
  auto lease = pool_.acquire();
  out["documents"] = repo::uploadedDocuments(lease.conn(), bookingId);
  json payments = json::array();
  for (const PaymentRow& p : repo::paymentsForBooking(lease.conn(), bookingId)) payments.push_back(jsonio::paymentJson(p));
  out["payments"] = payments;
  json next = json::array();
  for (const auto& s : status::next(out["status"].get<std::string>())) next.push_back(s);
  out["allowedNextStatuses"] = next;
  return out;
}

json AdminService::changeBookingStatus(int bookingId, const std::string& to, const std::string& note, const AuditCtx& ac) {
  json before = bookingDetail(bookingId, ac.adminId);  // 404 if it does not exist
  const std::string from = before["status"].get<std::string>();
  bookings_.changeStatus(bookingId, to, note, ac.adminId);  // checks the workflow, notifies the applicant
  {
    auto lease = pool_.acquire();
    json d;
    d["from"] = from;
    d["to"] = to;
    if (!note.empty()) d["note"] = note;
    audit(lease.conn(), ac, "booking.status", "Booking", std::to_string(bookingId), d);
  }
  return bookingDetail(bookingId, ac.adminId);
}

json AdminService::reviewDocument(int documentId, const std::string& status, const AuditCtx& ac) {
  if (status != "Accepted" && status != "Rejected" && status != "Pending") {
    Validator v;
    v.add("status", "status must be Accepted, Rejected or Pending");
    ensureValid(v);
  }
  return tx([&](nanodbc::connection& conn) {
    if (!repo::setUploadedDocumentStatus(conn, documentId, status)) throw ApiError(404, "DOCUMENT_NOT_FOUND", "Document not found");
    json d;
    d["status"] = status;
    audit(conn, ac, "document.review", "UploadedDocument", std::to_string(documentId), d);
    json out;
    out["id"] = documentId;
    out["status"] = status;
    return out;
  });
}

// ------------------------------------------------------------------ countries
json AdminService::countries() {
  auto lease = pool_.acquire();
  return repo::adminCountries(lease.conn());
}

json AdminService::createCountry(const json& body, const AuditCtx& ac) {
  Validator v;
  std::string code = validation::toUpperAscii(validation::trim(jsonString(body, "code")));
  std::string nameEn, nameAr, region;
  bool active = true;
  if (code.size() != 2 || !allLetters(code)) v.add("code", "code must be two capital letters (e.g. SA)");
  readLabel(body, "nameEn", 2, 80, v, nameEn, true);
  readLabel(body, "nameAr", 2, 80, v, nameAr, true);
  readLabel(body, "region", 2, 40, v, region, true);
  readBool(body, "isActive", v, active);
  ensureValid(v);
  json out = tx([&](nanodbc::connection& conn) {
    const int id = repo::insertCountry(conn, code, nameEn, nameAr, region, active);
    json d;
    d["code"] = code;
    d["nameEn"] = nameEn;
    audit(conn, ac, "country.create", "Country", std::to_string(id), d);
    return findById(repo::adminCountries(conn), id);
  });
  refreshCaches();
  return out;
}

json AdminService::updateCountry(int id, const json& body, const AuditCtx& ac) {
  json out = tx([&](nanodbc::connection& conn) {
    const json before = findById(repo::adminCountries(conn), id);
    if (before.is_null()) throw ApiError(404, "COUNTRY_NOT_FOUND", "Country not found");
    Validator v;
    std::string nameEn = before["nameEn"].get<std::string>(), nameAr = before["nameAr"].get<std::string>(), region = before["region"].get<std::string>();
    bool active = before["isActive"].get<bool>();
    readLabel(body, "nameEn", 2, 80, v, nameEn, false);
    readLabel(body, "nameAr", 2, 80, v, nameAr, false);
    readLabel(body, "region", 2, 40, v, region, false);
    readBool(body, "isActive", v, active);
    ensureValid(v);
    repo::updateCountry(conn, id, nameEn, nameAr, region, active);
    json d;
    changed(d, "nameEn", before["nameEn"].get<std::string>(), nameEn);
    changed(d, "nameAr", before["nameAr"].get<std::string>(), nameAr);
    changed(d, "region", before["region"].get<std::string>(), region);
    changed(d, "isActive", before["isActive"].get<bool>(), active);
    audit(conn, ac, "country.update", "Country", std::to_string(id), d);
    return findById(repo::adminCountries(conn), id);
  });
  refreshCaches();
  return out;
}

json AdminService::deleteCountry(int id, const AuditCtx& ac) {
  json out = tx([&](nanodbc::connection& conn) {
    const json before = findById(repo::adminCountries(conn), id);
    if (before.is_null()) throw ApiError(404, "COUNTRY_NOT_FOUND", "Country not found");
    repo::deleteCountry(conn, id);  // fails with IN_USE while visas exist
    json d;
    d["code"] = before["code"].get<std::string>();
    audit(conn, ac, "country.delete", "Country", std::to_string(id), d);
    json r;
    r["deleted"] = true;
    r["id"] = id;
    return r;
  });
  refreshCaches();
  return out;
}

// ------------------------------------------------------------------ visas
json AdminService::visas(int countryId, int visaTypeId) {
  auto lease = pool_.acquire();
  return repo::adminVisas(lease.conn(), countryId, visaTypeId);
}

json AdminService::createVisa(const json& body, const AuditCtx& ac) {
  Validator v;
  long long countryId = 0, typeId = 0, processing = 0, validity = 0, maxStay = 0;
  double fee = 0;
  std::string currency = "USD";
  bool active = true;
  readInt(body, "countryId", 1, 1000000000, v, countryId, true);
  readInt(body, "visaTypeId", 1, 1000000000, v, typeId, true);
  readNumber(body, "fee", 0, 100000, v, fee, true);
  readInt(body, "processingDays", 1, 365, v, processing, true);
  readInt(body, "validityDays", 1, 3650, v, validity, true);
  readInt(body, "maxStayDays", 1, 3650, v, maxStay, true);
  if (jsonHas(body, "currency")) {
    currency = validation::toUpperAscii(validation::trim(jsonString(body, "currency")));
    if (currency.size() != 3 || !allLetters(currency)) v.add("currency", "currency must be a 3-letter code such as USD");
  }
  readBool(body, "isActive", v, active);
  ensureValid(v);
  return tx([&](nanodbc::connection& conn) {
    const int id = repo::insertVisa(conn, static_cast<int>(countryId), static_cast<int>(typeId), fee, currency, static_cast<int>(processing),
                                    static_cast<int>(validity), static_cast<int>(maxStay), active);
    json d;
    d["countryId"] = static_cast<int>(countryId);
    d["visaTypeId"] = static_cast<int>(typeId);
    d["fee"] = fee;
    audit(conn, ac, "visa.create", "Visa", std::to_string(id), d);
    return findById(repo::adminVisas(conn, 0, 0), id);
  });
}

json AdminService::updateVisa(int id, const json& body, const AuditCtx& ac) {
  return tx([&](nanodbc::connection& conn) {
    const json before = findById(repo::adminVisas(conn, 0, 0), id);
    if (before.is_null()) throw ApiError(404, "VISA_NOT_FOUND", "Visa not found");
    Validator v;
    double fee = before["fee"].get<double>();
    long long processing = before["processingDays"].get<int>(), validity = before["validityDays"].get<int>(), maxStay = before["maxStayDays"].get<int>();
    std::string currency = before["currency"].get<std::string>();
    bool active = before["isActive"].get<bool>();
    readNumber(body, "fee", 0, 100000, v, fee, false);
    readInt(body, "processingDays", 1, 365, v, processing, false);
    readInt(body, "validityDays", 1, 3650, v, validity, false);
    readInt(body, "maxStayDays", 1, 3650, v, maxStay, false);
    if (jsonHas(body, "currency")) {
      currency = validation::toUpperAscii(validation::trim(jsonString(body, "currency")));
      if (currency.size() != 3 || !allLetters(currency)) v.add("currency", "currency must be a 3-letter code such as USD");
    }
    readBool(body, "isActive", v, active);
    ensureValid(v);
    repo::updateVisa(conn, id, fee, currency, static_cast<int>(processing), static_cast<int>(validity), static_cast<int>(maxStay), active);
    json d;
    changed(d, "fee", before["fee"].get<double>(), fee);
    changed(d, "currency", before["currency"].get<std::string>(), currency);
    changed(d, "processingDays", before["processingDays"].get<int>(), static_cast<int>(processing));
    changed(d, "validityDays", before["validityDays"].get<int>(), static_cast<int>(validity));
    changed(d, "maxStayDays", before["maxStayDays"].get<int>(), static_cast<int>(maxStay));
    changed(d, "isActive", before["isActive"].get<bool>(), active);
    audit(conn, ac, "visa.update", "Visa", std::to_string(id), d);
    return findById(repo::adminVisas(conn, 0, 0), id);
  });
}

json AdminService::deleteVisa(int id, const AuditCtx& ac) {
  return tx([&](nanodbc::connection& conn) {
    if (findById(repo::adminVisas(conn, 0, 0), id).is_null()) throw ApiError(404, "VISA_NOT_FOUND", "Visa not found");
    repo::deleteVisa(conn, id);  // IN_USE when bookings reference it
    json d;
    audit(conn, ac, "visa.delete", "Visa", std::to_string(id), d);
    json r;
    r["deleted"] = true;
    r["id"] = id;
    return r;
  });
}

json AdminService::documents(int visaId) {
  auto lease = pool_.acquire();
  return repo::visaDocuments(lease.conn(), visaId);
}

json AdminService::createDocument(int visaId, const json& body, const AuditCtx& ac) {
  Validator v;
  std::string nameEn, nameAr;
  bool mandatory = true;
  readLabel(body, "nameEn", 2, 150, v, nameEn, true);
  readLabel(body, "nameAr", 2, 150, v, nameAr, true);
  readBool(body, "mandatory", v, mandatory);
  ensureValid(v);
  return tx([&](nanodbc::connection& conn) {
    if (findById(repo::adminVisas(conn, 0, 0), visaId).is_null()) throw ApiError(404, "VISA_NOT_FOUND", "Visa not found");
    const int id = repo::insertDocument(conn, visaId, nameEn, nameAr, mandatory);
    json d;
    d["visaId"] = visaId;
    d["nameEn"] = nameEn;
    audit(conn, ac, "document.create", "RequiredDocument", std::to_string(id), d);
    return findById(repo::visaDocuments(conn, visaId), id);
  });
}

json AdminService::updateDocument(int id, const json& body, const AuditCtx& ac) {
  return tx([&](nanodbc::connection& conn) {
    Validator v;
    std::string nameEn, nameAr;
    bool mandatory = true;
    readLabel(body, "nameEn", 2, 150, v, nameEn, true);
    readLabel(body, "nameAr", 2, 150, v, nameAr, true);
    readBool(body, "mandatory", v, mandatory);
    ensureValid(v);
    if (!repo::updateDocument(conn, id, nameEn, nameAr, mandatory)) throw ApiError(404, "DOCUMENT_NOT_FOUND", "Document not found");
    json d;
    d["nameEn"] = nameEn;
    d["mandatory"] = mandatory;
    audit(conn, ac, "document.update", "RequiredDocument", std::to_string(id), d);
    json r;
    r["id"] = id;
    r["nameEn"] = nameEn;
    r["nameAr"] = nameAr;
    r["mandatory"] = mandatory;
    return r;
  });
}

json AdminService::deleteDocument(int id, const AuditCtx& ac) {
  return tx([&](nanodbc::connection& conn) {
    if (!repo::deleteDocument(conn, id)) throw ApiError(404, "DOCUMENT_NOT_FOUND", "Document not found");
    json d;
    audit(conn, ac, "document.delete", "RequiredDocument", std::to_string(id), d);
    json r;
    r["deleted"] = true;
    r["id"] = id;
    return r;
  });
}

// ------------------------------------------------------------------ centers and the graph
namespace {

json centersWithServices(nanodbc::connection& conn) {
  const json rows = repo::adminCenters(conn);
  const json svc = repo::centerServices(conn);
  std::unordered_map<int, json> byCenter;
  for (const auto& s : svc) {
    json& arr = byCenter[s["centerId"].get<int>()];
    if (arr.is_null()) arr = json::array();
    arr.push_back(s["visaTypeId"].get<int>());
  }
  json out = json::array();
  for (const auto& r : rows) {
    json c = r;
    auto it = byCenter.find(r["id"].get<int>());
    c["visaTypeIds"] = it == byCenter.end() ? json::array() : it->second;
    out.push_back(c);
  }
  return out;
}

// The edges plus a connectivity check: centers that cannot be reached from the first active center.
json connectionsPayload(nanodbc::connection& conn) {
  const json edges = repo::adminConnections(conn);
  const json centers = repo::adminCenters(conn);
  std::vector<std::string> codes;
  std::unordered_map<int, int> index;
  for (const auto& c : centers)
    if (c["isActive"].get<bool>()) {
      index[c["id"].get<int>()] = static_cast<int>(codes.size());
      codes.push_back(c["code"].get<std::string>());
    }
  algo::Graph g(codes.size());
  for (const auto& e : edges) {
    auto a = index.find(e["fromCenterId"].get<int>());
    auto b = index.find(e["toCenterId"].get<int>());
    if (a != index.end() && b != index.end()) g.addEdge(a->second, b->second, static_cast<double>(e["minutes"].get<int>()));
  }
  json unreachable = json::array();
  if (!codes.empty()) {
    const algo::ShortestPaths r = algo::dijkstra(g, 0);
    for (std::size_t i = 1; i < codes.size(); ++i)
      if (!r.reachable(static_cast<int>(i))) unreachable.push_back(codes[i]);
  }
  json out;
  out["connections"] = edges;
  out["unreachable"] = unreachable;
  out["referenceCenter"] = codes.empty() ? std::string() : codes.front();
  return out;
}

struct CenterFields {
  std::string code, nameEn, nameAr, address, phone;
  long long cityId = 0;
  double lat = 0, lon = 0;
  bool active = true;
};

void readCenter(const json& body, Validator& v, CenterFields& f, bool required) {
  readInt(body, "cityId", 1, 1000000000, v, f.cityId, required);
  readLabel(body, "nameEn", 2, 120, v, f.nameEn, required);
  readLabel(body, "nameAr", 2, 120, v, f.nameAr, required);
  readNumber(body, "latitude", -90, 90, v, f.lat, required);
  readNumber(body, "longitude", -180, 180, v, f.lon, required);
  readBool(body, "isActive", v, f.active);
  if (jsonHas(body, "address")) {
    f.address = validation::trim(jsonString(body, "address"));
    if (f.address.size() > 200) v.add("address", "address is too long (max 200 characters)");
  }
  if (jsonHas(body, "phone")) {
    f.phone = validation::trim(jsonString(body, "phone"));
    if (!f.phone.empty() && !validation::isValidPhone(f.phone)) v.add("phone", "phone number is not valid");
  }
}

std::vector<int> readTypeIds(const json& body, Validator& v) {
  bool bad = false;
  std::vector<int> out;
  for (long long x : jsonIntArray(body, "visaTypeIds", bad)) {
    if (x < 1 || x > 1000000000) bad = true;
    else out.push_back(static_cast<int>(x));
  }
  if (bad) v.add("visaTypeIds", "visaTypeIds must be a list of visa type ids");
  return out;
}

}  // namespace

json AdminService::centers() {
  auto lease = pool_.acquire();
  return centersWithServices(lease.conn());
}

json AdminService::createCenter(const json& body, const AuditCtx& ac) {
  Validator v;
  CenterFields f;
  f.code = validation::toUpperAscii(validation::trim(jsonString(body, "code")));
  bool codeOk = f.code.size() >= 3 && f.code.size() <= 10;
  for (char c : f.code) codeOk = codeOk && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-');
  if (!codeOk) v.add("code", "code must be 3-10 characters: capital letters, digits or -");
  readCenter(body, v, f, true);
  const std::vector<int> typeIds = readTypeIds(body, v);
  ensureValid(v);
  json out = tx([&](nanodbc::connection& conn) {
    const int id = repo::insertCenter(conn, f.code, static_cast<int>(f.cityId), f.nameEn, f.nameAr, f.address, f.lat, f.lon, f.phone, f.active);
    if (!typeIds.empty()) repo::replaceCenterServices(conn, id, typeIds);
    json d;
    d["code"] = f.code;
    d["nameEn"] = f.nameEn;
    audit(conn, ac, "center.create", "Center", std::to_string(id), d);
    return findById(centersWithServices(conn), id);
  });
  refreshCaches();
  return out;
}

json AdminService::updateCenter(int id, const json& body, const AuditCtx& ac) {
  json out = tx([&](nanodbc::connection& conn) {
    const json before = findById(centersWithServices(conn), id);
    if (before.is_null()) throw ApiError(404, "CENTER_NOT_FOUND", "Center not found");
    Validator v;
    CenterFields f;
    f.cityId = before["cityId"].get<int>();
    f.nameEn = before["nameEn"].get<std::string>();
    f.nameAr = before["nameAr"].get<std::string>();
    f.address = before["address"].get<std::string>();
    f.phone = before["phone"].get<std::string>();
    f.lat = before["latitude"].get<double>();
    f.lon = before["longitude"].get<double>();
    f.active = before["isActive"].get<bool>();
    readCenter(body, v, f, false);
    ensureValid(v);
    repo::updateCenter(conn, id, static_cast<int>(f.cityId), f.nameEn, f.nameAr, f.address, f.lat, f.lon, f.phone, f.active);
    json d;
    changed(d, "cityId", before["cityId"].get<int>(), static_cast<int>(f.cityId));
    changed(d, "nameEn", before["nameEn"].get<std::string>(), f.nameEn);
    changed(d, "nameAr", before["nameAr"].get<std::string>(), f.nameAr);
    changed(d, "latitude", before["latitude"].get<double>(), f.lat);
    changed(d, "longitude", before["longitude"].get<double>(), f.lon);
    changed(d, "isActive", before["isActive"].get<bool>(), f.active);
    audit(conn, ac, "center.update", "Center", std::to_string(id), d);
    return findById(centersWithServices(conn), id);
  });
  refreshCaches();
  return out;
}

json AdminService::deleteCenter(int id, const AuditCtx& ac) {
  json out = tx([&](nanodbc::connection& conn) {
    const json before = findById(centersWithServices(conn), id);
    if (before.is_null()) throw ApiError(404, "CENTER_NOT_FOUND", "Center not found");
    repo::deleteCenter(conn, id);  // IN_USE while it has slots or graph edges
    json d;
    d["code"] = before["code"].get<std::string>();
    audit(conn, ac, "center.delete", "Center", std::to_string(id), d);
    json r;
    r["deleted"] = true;
    r["id"] = id;
    return r;
  });
  refreshCaches();
  return out;
}

json AdminService::setCenterServices(int id, const json& body, const AuditCtx& ac) {
  Validator v;
  const std::vector<int> typeIds = readTypeIds(body, v);
  if (!jsonHas(body, "visaTypeIds")) v.add("visaTypeIds", "visaTypeIds is required");
  ensureValid(v);
  json out = tx([&](nanodbc::connection& conn) {
    if (findById(repo::adminCenters(conn), id).is_null()) throw ApiError(404, "CENTER_NOT_FOUND", "Center not found");
    repo::replaceCenterServices(conn, id, typeIds);
    json d;
    json ids = json::array();
    for (int t : typeIds) ids.push_back(t);
    d["visaTypeIds"] = ids;
    audit(conn, ac, "center.services", "Center", std::to_string(id), d);
    return findById(centersWithServices(conn), id);
  });
  refreshCaches();
  return out;
}

json AdminService::connections() {
  auto lease = pool_.acquire();
  return connectionsPayload(lease.conn());
}

json AdminService::createConnection(const json& body, const AuditCtx& ac) {
  Validator v;
  long long from = 0, to = 0, minutes = 0;
  readInt(body, "fromCenterId", 1, 1000000000, v, from, true);
  readInt(body, "toCenterId", 1, 1000000000, v, to, true);
  readInt(body, "minutes", 1, 3000, v, minutes, true);
  if (from != 0 && from == to) v.add("toCenterId", "a center cannot be connected to itself");
  ensureValid(v);
  const int a = static_cast<int>(from < to ? from : to), b = static_cast<int>(from < to ? to : from);  // stored once, smaller id first
  json out = tx([&](nanodbc::connection& conn) {
    const int id = repo::insertConnection(conn, a, b, static_cast<int>(minutes));
    json d;
    d["fromCenterId"] = a;
    d["toCenterId"] = b;
    d["minutes"] = static_cast<int>(minutes);
    audit(conn, ac, "connection.create", "CenterConnection", std::to_string(id), d);
    json payload = connectionsPayload(conn);
    payload["id"] = id;
    return payload;
  });
  refreshCaches();
  return out;
}

json AdminService::updateConnection(int id, const json& body, const AuditCtx& ac) {
  Validator v;
  long long minutes = 0;
  readInt(body, "minutes", 1, 3000, v, minutes, true);
  ensureValid(v);
  json out = tx([&](nanodbc::connection& conn) {
    const json before = findById(repo::adminConnections(conn), id);
    if (before.is_null()) throw ApiError(404, "CONNECTION_NOT_FOUND", "Connection not found");
    repo::updateConnection(conn, id, static_cast<int>(minutes));
    json d;
    changed(d, "minutes", before["minutes"].get<int>(), static_cast<int>(minutes));
    audit(conn, ac, "connection.update", "CenterConnection", std::to_string(id), d);
    return connectionsPayload(conn);
  });
  refreshCaches();
  return out;
}

json AdminService::deleteConnection(int id, const AuditCtx& ac) {
  json out = tx([&](nanodbc::connection& conn) {
    const json before = findById(repo::adminConnections(conn), id);
    if (before.is_null()) throw ApiError(404, "CONNECTION_NOT_FOUND", "Connection not found");
    repo::deleteConnection(conn, id);
    json d;
    d["from"] = before["fromCode"].get<std::string>();
    d["to"] = before["toCode"].get<std::string>();
    audit(conn, ac, "connection.delete", "CenterConnection", std::to_string(id), d);
    return connectionsPayload(conn);
  });
  refreshCaches();
  return out;
}

// ------------------------------------------------------------------ slots
json AdminService::slots(int centerId, int visaTypeId, const std::string& from, const std::string& to, int limit) {
  Validator v;
  if (!from.empty() && !validation::parseDate(from)) v.add("from", "from must be YYYY-MM-DD");
  if (!to.empty() && !validation::parseDate(to)) v.add("to", "to must be YYYY-MM-DD");
  ensureValid(v);
  auto lease = pool_.acquire();
  return repo::adminSlots(lease.conn(), centerId, visaTypeId, from, to, limit);
}

json AdminService::createSlots(const json& body, const AuditCtx& ac) {
  Validator v;
  long long centerId = 0, typeId = 0, capacity = 0;
  readInt(body, "centerId", 1, 1000000000, v, centerId, true);
  readInt(body, "visaTypeId", 1, 1000000000, v, typeId, true);
  readInt(body, "capacity", 1, 500, v, capacity, true);
  const std::string from = validation::trim(jsonString(body, "from")), to = validation::trim(jsonString(body, "to"));
  bool bad = false;
  const std::vector<std::string> times = jsonStringArray(body, "times", bad);
  if (bad) v.add("times", "times must be a list of HH:MM strings");
  std::vector<int> skip = {5, 6};  // Friday and Saturday unless told otherwise
  if (jsonHas(body, "skipWeekdays")) {
    bool badSkip = false;
    skip.clear();
    for (long long w : jsonIntArray(body, "skipWeekdays", badSkip)) skip.push_back(static_cast<int>(w));
    if (badSkip) v.add("skipWeekdays", "skipWeekdays must be a list of numbers 0-6");
  }
  ensureValid(v);
  const auto plan = slotgen::plan(from, to, times, skip);
  if (!plan.second.empty()) {
    Validator pv;
    pv.add("range", plan.second);
    ensureValid(pv);
  }
  std::vector<std::pair<std::string, std::string>> dateTimes;
  for (const auto& s : plan.first) dateTimes.push_back({s.date, s.time});
  return tx([&](nanodbc::connection& conn) {
    if (!repo::centerServesType(conn, static_cast<int>(centerId), static_cast<int>(typeId)))
      throw ApiError(422, "CENTER_DOES_NOT_SERVE_TYPE", "This center does not offer this visa type. Add it to the center's services first.");
    const int created = repo::insertSlotsIfMissing(conn, static_cast<int>(centerId), static_cast<int>(typeId), static_cast<int>(capacity), dateTimes);
    json d;
    d["centerId"] = static_cast<int>(centerId);
    d["visaTypeId"] = static_cast<int>(typeId);
    d["from"] = from;
    d["to"] = to;
    d["created"] = created;
    audit(conn, ac, "slot.bulk", "Slot", "", d);
    json r;
    r["requested"] = dateTimes.size();
    r["created"] = created;
    r["skipped"] = static_cast<int>(dateTimes.size()) - created;
    return r;
  });
}

json AdminService::updateSlot(int id, const json& body, const AuditCtx& ac) {
  Validator v;
  long long capacity = 0;
  readInt(body, "capacity", 1, 500, v, capacity, true);
  ensureValid(v);
  return tx([&](nanodbc::connection& conn) {
    const auto before = repo::adminSlotById(conn, id);
    if (!before) throw ApiError(404, "SLOT_NOT_FOUND", "Slot not found");
    if (capacity < (*before)["booked"].get<int>()) throw ApiError(409, "BELOW_BOOKED", "The capacity cannot be lower than the number of bookings already made");
    repo::updateSlotCapacity(conn, id, static_cast<int>(capacity));
    json d;
    changed(d, "capacity", (*before)["capacity"].get<int>(), static_cast<int>(capacity));
    audit(conn, ac, "slot.update", "Slot", std::to_string(id), d);
    return *repo::adminSlotById(conn, id);
  });
}

json AdminService::deleteSlot(int id, const AuditCtx& ac) {
  return tx([&](nanodbc::connection& conn) {
    const auto before = repo::adminSlotById(conn, id);
    if (!before) throw ApiError(404, "SLOT_NOT_FOUND", "Slot not found");
    if ((*before)["booked"].get<int>() > 0) throw ApiError(409, "HAS_BOOKINGS", "This slot has bookings. Move or cancel them first.");
    repo::deleteEmptySlot(conn, id);
    json d;
    d["date"] = (*before)["date"].get<std::string>();
    d["time"] = (*before)["time"].get<std::string>();
    audit(conn, ac, "slot.delete", "Slot", std::to_string(id), d);
    json r;
    r["deleted"] = true;
    r["id"] = id;
    return r;
  });
}

// ------------------------------------------------------------------ users and agents
json AdminService::users() {
  auto lease = pool_.acquire();
  return repo::adminUsers(lease.conn());
}

json AdminService::createAgent(const json& body, const AuditCtx& ac) {
  Validator v;
  NewUser u;
  u.fullName = validation::trim(jsonString(body, "fullName"));
  u.email = validation::toLowerAscii(validation::trim(jsonString(body, "email")));
  const std::string password = jsonString(body, "password");
  u.phone = validation::trim(jsonString(body, "phone"));
  u.language = jsonHas(body, "language") ? jsonString(body, "language") : "ar";
  if (!validation::isValidPersonName(u.fullName)) v.add("fullName", "Full name must be 2-120 characters");
  if (!validation::isValidEmail(u.email)) v.add("email", "A valid e-mail address is required");
  if (!validation::isValidPassword(password)) v.add("password", "Password must be 8-128 characters with a letter and a digit");
  if (!u.phone.empty() && !validation::isValidPhone(u.phone)) v.add("phone", "Phone number is not valid");
  if (u.language != "ar" && u.language != "en") v.add("language", "language must be ar or en");
  ensureValid(v);
  u.passwordHash = crypto::hashPassword(password);  // CPU heavy: done before the transaction
  return tx([&](nanodbc::connection& conn) {
    if (repo::userByEmail(conn, u.email)) throw ApiError(409, "EMAIL_TAKEN", "This e-mail is already registered");
    const int id = repo::insertStaffUser(conn, u, "Agent");
    json d;
    d["email"] = u.email;
    d["role"] = "Agent";
    audit(conn, ac, "user.create", "User", std::to_string(id), d);
    return findById(repo::adminUsers(conn), id);
  });
}

json AdminService::setUserActive(int id, const json& body, const AuditCtx& ac) {
  Validator v;
  bool active = true;
  if (!jsonHas(body, "isActive")) v.add("isActive", "isActive is required");
  readBool(body, "isActive", v, active);
  ensureValid(v);
  if (id == ac.adminId && !active) throw ApiError(400, "CANNOT_DEACTIVATE_SELF", "You cannot deactivate your own account");
  return tx([&](nanodbc::connection& conn) {
    const json before = findById(repo::adminUsers(conn), id);
    if (before.is_null()) throw ApiError(404, "USER_NOT_FOUND", "User not found");
    if (before["role"].get<std::string>() == "Admin") throw ApiError(409, "ADMIN_PROTECTED", "Administrator accounts cannot be changed here");
    repo::setUserActive(conn, id, active);
    json d;
    changed(d, "isActive", before["isActive"].get<bool>(), active);
    audit(conn, ac, "user.active", "User", std::to_string(id), d);
    return findById(repo::adminUsers(conn), id);
  });
}

json AdminService::auditEntries(int limit) {
  auto lease = pool_.acquire();
  return repo::auditLog(lease.conn(), limit);
}
