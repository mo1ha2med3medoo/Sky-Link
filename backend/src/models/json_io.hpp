#pragma once
// Conversion of model structs to the JSON the API returns (camelCase keys).
#include <nlohmann/json.hpp>

#include "models/models.hpp"

namespace jsonio {

using nlohmann::json;

inline json userJson(const User& u) {
  json j = {{"id", u.id}, {"fullName", u.fullName}, {"email", u.email}, {"role", u.role}, {"language", u.language}};
  j["phone"] = u.phone.empty() ? json(nullptr) : json(u.phone);
  j["gender"] = u.gender.empty() ? json(nullptr) : json(u.gender);
  j["cityId"] = u.cityId == 0 ? json(nullptr) : json(u.cityId);
  return j;
}

inline json countryJson(const Country& c) {
  return {{"id", c.id}, {"code", c.code}, {"nameEn", c.nameEn}, {"nameAr", c.nameAr}, {"region", c.region}};
}

inline json visaTypeJson(const VisaType& t) {
  return {{"id", t.id}, {"code", t.code}, {"nameEn", t.nameEn}, {"nameAr", t.nameAr}, {"description", t.description}};
}

inline json cityJson(const City& c) {
  return {{"id", c.id}, {"nameEn", c.nameEn}, {"nameAr", c.nameAr}, {"countryCode", c.countryCode},
          {"latitude", c.latitude}, {"longitude", c.longitude}};
}

inline json centerJson(const Center& c) {
  return {{"id", c.id}, {"code", c.code}, {"cityId", c.cityId}, {"nameEn", c.nameEn}, {"nameAr", c.nameAr},
          {"address", c.address}, {"latitude", c.latitude}, {"longitude", c.longitude}, {"phone", c.phone}};
}

inline json visaJson(const VisaRow& v) {
  return {{"id", v.id},
          {"country", {{"id", v.countryId}, {"code", v.countryCode}, {"nameEn", v.countryNameEn}, {"nameAr", v.countryNameAr}}},
          {"visaType", {{"id", v.typeId}, {"code", v.typeCode}, {"nameEn", v.typeNameEn}, {"nameAr", v.typeNameAr}}},
          {"fee", v.fee}, {"currency", v.currency}, {"processingDays", v.processingDays},
          {"validityDays", v.validityDays}, {"maxStayDays", v.maxStayDays}};
}

inline json docJson(const RequiredDoc& d) {
  return {{"id", d.id}, {"nameEn", d.nameEn}, {"nameAr", d.nameAr}, {"mandatory", d.mandatory}};
}

inline json slotJson(const SlotRow& s) {
  return {{"id", s.id}, {"centerId", s.centerId}, {"date", s.date}, {"time", s.time.substr(0, 5)},
          {"capacity", s.capacity}, {"booked", s.booked}, {"remaining", s.capacity - s.booked}};
}

inline json bookingJson(const BookingRow& b) {
  return {{"id", b.id},
          {"reference", b.reference},
          {"status", b.status},
          {"fee", b.fee},
          {"currency", b.currency},
          {"travelDate", b.travelDate.empty() ? json(nullptr) : json(b.travelDate)},
          {"createdAt", b.createdAt + "Z"},
          {"updatedAt", b.updatedAt + "Z"},
          {"visa", {{"id", b.visaId},
                    {"country", {{"code", b.countryCode}, {"nameEn", b.countryNameEn}, {"nameAr", b.countryNameAr}}},
                    {"visaType", {{"code", b.typeCode}, {"nameEn", b.typeNameEn}, {"nameAr", b.typeNameAr}}}}},
          {"appointment", {{"slotId", b.slotId}, {"date", b.slotDate}, {"time", b.slotTime.substr(0, 5)},
                           {"center", {{"id", b.centerId}, {"code", b.centerCode}, {"nameEn", b.centerNameEn},
                                       {"nameAr", b.centerNameAr},
                                       {"city", {{"id", b.cityId}, {"nameEn", b.cityNameEn}, {"nameAr", b.cityNameAr}}}}}}}};
}

inline json applicantJson(const ApplicantRow& a) {
  json j = {{"fullName", a.fullName}, {"passportNumber", a.passportNumber}, {"nationality", a.nationality},
            {"dateOfBirth", a.dateOfBirth}, {"passportExpiry", a.passportExpiry}};
  j["gender"] = a.gender.empty() ? json(nullptr) : json(a.gender);
  j["phone"] = a.phone.empty() ? json(nullptr) : json(a.phone);
  j["email"] = a.email.empty() ? json(nullptr) : json(a.email);
  return j;
}

inline json timelineJson(const std::vector<TimelineEntry>& t) {
  json arr = json::array();
  for (const auto& e : t) {
    json j = {{"status", e.newStatus}, {"at", e.changedAt + "Z"}};
    j["from"] = e.oldStatus.empty() ? json(nullptr) : json(e.oldStatus);
    j["note"] = e.note.empty() ? json(nullptr) : json(e.note);
    arr.push_back(j);
  }
  return arr;
}

inline json paymentJson(const PaymentRow& p) {
  json j = {{"id", p.id}, {"bookingId", p.bookingId}, {"amount", p.amount}, {"currency", p.currency}, {"method", p.method},
            {"cardLast4", p.cardLast4}, {"status", p.status}, {"providerRef", p.providerRef}, {"createdAt", p.createdAt + "Z"}};
  j["failureReason"] = p.failureReason.empty() ? json(nullptr) : json(p.failureReason);
  return j;
}

// The front-end builds the visible text from "event" + "params" in the user's language.
// Old rows (before this format) have plain text in the body; they are returned as "legacyText".
inline json notificationJson(const NotificationRow& n) {
  json j;
  j["id"] = n.id;
  j["category"] = n.category;
  j["event"] = n.event;
  j["isRead"] = n.isRead;
  j["bookingId"] = n.bookingId == 0 ? json(nullptr) : json(n.bookingId);
  j["createdAt"] = n.createdAt + "Z";
  json params = json::parse(n.body, nullptr, false);
  if (params.is_discarded() || !params.is_object()) {
    j["params"] = json::object();
    j["legacyText"] = n.body;
  } else {
    j["params"] = params;
    j["legacyText"] = nullptr;
  }
  return j;
}

inline json adminBookingJson(const AdminBookingRow& b) {
  return {{"id", b.id},
          {"reference", b.reference},
          {"status", b.status},
          {"fee", b.fee},
          {"currency", b.currency},
          {"createdAt", b.createdAt + "Z"},
          {"appointment", {{"date", b.appointmentDate}, {"time", b.appointmentTime.substr(0, 5)},
                           {"center", {{"nameEn", b.centerNameEn}, {"nameAr", b.centerNameAr}}}}},
          {"applicant", {{"name", b.applicantName}, {"passport", b.passport}}},
          {"user", {{"name", b.userName}, {"email", b.userEmail}}},
          {"visa", {{"country", {{"nameEn", b.countryNameEn}, {"nameAr", b.countryNameAr}}},
                    {"visaType", {{"nameEn", b.typeNameEn}, {"nameAr", b.typeNameAr}}}}}};
}

}  // namespace jsonio
