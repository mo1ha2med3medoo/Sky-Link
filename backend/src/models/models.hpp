#pragma once
// Plain data structures shared by repositories, services and controllers.
#include <string>
#include <vector>

struct User {
  int id = 0;
  std::string fullName, email, passwordHash, role, phone, gender, language = "ar";
  int cityId = 0;  // 0 = none
  bool active = true;
};

struct NewUser {
  std::string fullName, email, passwordHash, phone, gender, language = "ar";
  int cityId = 0;
};

struct Country { int id = 0; std::string code, nameEn, nameAr, region; };
struct VisaType { int id = 0; std::string code, nameEn, nameAr, description; };
struct City { int id = 0; std::string nameEn, nameAr, countryCode; double latitude = 0, longitude = 0; };
struct Center {
  int id = 0, cityId = 0;
  std::string code, nameEn, nameAr, address, phone;
  double latitude = 0, longitude = 0;
};
struct ConnectionRow { int from = 0, to = 0, minutes = 0; };

struct VisaRow {
  int id = 0, countryId = 0, typeId = 0;
  std::string countryCode, countryNameEn, countryNameAr, typeCode, typeNameEn, typeNameAr, currency;
  double fee = 0;
  int processingDays = 0, validityDays = 0, maxStayDays = 0;
};

struct VisaFilter {
  std::string country;  // 2-letter code or numeric id
  std::string type;     // code (TOURIST) or numeric id
  std::vector<int> countryIds;
  bool restrictCountryIds = false;
  bool hasMaxFee = false, hasMaxDays = false;
  double maxFee = 0;
  int maxProcessingDays = 0;
};

struct RequiredDoc { int id = 0; std::string nameEn, nameAr; bool mandatory = true; };

struct SlotRow {
  int id = 0, centerId = 0, visaTypeId = 0, capacity = 0, booked = 0;
  std::string date, time;  // "YYYY-MM-DD", "HH:MM:SS"
};

struct SlotLock {
  int id = 0, centerId = 0, visaTypeId = 0, capacity = 0, booked = 0;
  std::string date, time;
  bool inFuture = false;
};

struct BookingRow {
  int id = 0, userId = 0;
  std::string reference, status, currency, travelDate, createdAt, updatedAt;
  double fee = 0;
  int visaId = 0;
  std::string countryCode, countryNameEn, countryNameAr, typeCode, typeNameEn, typeNameAr;
  int slotId = 0;
  std::string slotDate, slotTime;
  int centerId = 0;
  std::string centerCode, centerNameEn, centerNameAr;
  int cityId = 0;
  std::string cityNameEn, cityNameAr;
};

struct ApplicantRow {
  std::string fullName, passportNumber, nationality, dateOfBirth, gender, passportExpiry, phone, email;
};

struct TimelineEntry { std::string oldStatus, newStatus, note, changedAt; };

struct BookingLock { int id = 0, userId = 0, slotId = 0, visaId = 0; std::string status; };

struct NewBooking {
  std::string reference, status, travelDate;
  int userId = 0, visaId = 0, slotId = 0;
  double fee = 0;
};
