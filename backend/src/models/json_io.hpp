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

}  // namespace jsonio
