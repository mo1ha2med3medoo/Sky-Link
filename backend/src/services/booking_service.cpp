#include "services/booking_service.hpp"

#include <algorithm>

#include "algorithms/text.hpp"
#include "core/api_error.hpp"
#include "core/crypto.hpp"
#include "core/json_util.hpp"
#include "core/validation.hpp"
#include "core/validation_error.hpp"
#include "models/json_io.hpp"
#include "repositories/repositories.hpp"
#include "services/notification_service.hpp"
#include "services/status_rules.hpp"
#include "services/status_service.hpp"

namespace {

using validation::Date;

std::string newReference() {  // VB-XXXXXXXX, 32-letter alphabet without look-alikes (O/0, I/1)
  static const char* alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  const std::string bytes = crypto::randomBytes(8);
  std::string ref = "VB-";
  for (unsigned char b : bytes) ref.push_back(alphabet[b % 32]);
  return ref;
}

bool canSee(const BookingRow& row, int requesterId, const std::string& role) {
  return row.userId == requesterId || role == "Admin" || role == "Agent";
}

[[noreturn]] void fieldError(int http, const std::string& code, const std::string& field, const std::string& message) {
  nlohmann::json details = nlohmann::json::array();
  nlohmann::json item;
  item["field"] = field;
  item["message"] = message;
  details.push_back(item);
  throw ApiError(http, code, message, details);
}

}  // namespace

CreateBookingInput BookingService::parseCreate(const nlohmann::json& body) {
  using namespace validation;
  Validator v;
  CreateBookingInput in;
  bool bad = false;
  const auto visaId = jsonInteger(body, "visaId", bad);
  if (bad || !visaId || *visaId < 1 || *visaId > 1000000000) v.add("visaId", "visaId must be a positive integer");
  else in.visaId = static_cast<int>(*visaId);
  bad = false;
  const auto slotId = jsonInteger(body, "slotId", bad);
  if (bad || !slotId || *slotId < 1 || *slotId > 1000000000) v.add("slotId", "slotId must be a positive integer");
  else in.slotId = static_cast<int>(*slotId);

  in.travelDate = trim(jsonString(body, "travelDate"));
  if (!in.travelDate.empty() && !parseDate(in.travelDate)) v.add("travelDate", "travelDate must be YYYY-MM-DD");

  const nlohmann::json empty = nlohmann::json::object();
  const nlohmann::json& a = (body.is_object() && body.contains("applicant") && body["applicant"].is_object()) ? body["applicant"] : empty;
  if (&a == &empty) v.add("applicant", "applicant object is required");
  ApplicantRow& ap = in.applicant;
  ap.fullName = trim(jsonString(a, "fullName"));
  ap.passportNumber = toUpperAscii(trim(jsonString(a, "passportNumber")));
  ap.nationality = trim(jsonString(a, "nationality"));
  ap.dateOfBirth = trim(jsonString(a, "dateOfBirth"));
  ap.gender = toUpperAscii(trim(jsonString(a, "gender")));
  ap.passportExpiry = trim(jsonString(a, "passportExpiry"));
  ap.phone = trim(jsonString(a, "phone"));
  ap.email = toLowerAscii(trim(jsonString(a, "email")));
  if (&a != &empty) {
    if (!isValidPersonName(ap.fullName)) v.add("applicant.fullName", "Full name must be 2-120 characters");
    if (!isValidPassport(ap.passportNumber)) v.add("applicant.passportNumber", "Passport number must be 6-12 letters or digits");
    if (!isValidPersonName(ap.nationality) || algo::text::decodeUtf8(ap.nationality).size() > 60)
      v.add("applicant.nationality", "Nationality is required (max 60 characters)");
    if (!parseDate(ap.dateOfBirth)) v.add("applicant.dateOfBirth", "dateOfBirth must be YYYY-MM-DD");
    if (!parseDate(ap.passportExpiry)) v.add("applicant.passportExpiry", "passportExpiry must be YYYY-MM-DD");
    if (!ap.gender.empty() && ap.gender != "M" && ap.gender != "F") v.add("applicant.gender", "Gender must be M or F");
    if (!ap.phone.empty() && !isValidPhone(ap.phone)) v.add("applicant.phone", "Phone number is not valid");
    if (!ap.email.empty() && !isValidEmail(ap.email)) v.add("applicant.email", "E-mail is not valid");
  }
  ensureValid(v);
  return in;
}

nlohmann::json BookingService::create(int userId, const CreateBookingInput& in) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();

  const auto visa = repo::visaById(conn, in.visaId);
  if (!visa) throw ApiError(404, "VISA_NOT_FOUND", "Visa not found");
  const Date today = *validation::parseDate(repo::now(conn).date);

  int bookingId = 0;
  {
    nanodbc::transaction txn(conn);  // rolls back automatically if anything below throws

    // Lock the slot row until commit: a second request for the same slot waits here and then
    // sees the updated counter, so the last place can only be given to one person.
    const auto slot = repo::lockSlot(conn, in.slotId);
    if (!slot) throw ApiError(404, "SLOT_NOT_FOUND", "Appointment slot not found");
    if (slot->visaTypeId != visa->typeId)
      throw ApiError(422, "SLOT_VISA_MISMATCH", "This slot is not for the selected visa type");
    if (!slot->inFuture) throw ApiError(422, "SLOT_IN_PAST", "This appointment time has already passed");
    if (slot->booked >= slot->capacity) throw ApiError(409, "SLOT_FULL", "This appointment slot is full");

    // Date rules that depend on today and on the appointment date.
    using namespace validation;
    const Date slotDate = *parseDate(slot->date);
    const Date dob = *parseDate(in.applicant.dateOfBirth);
    const Date expiry = *parseDate(in.applicant.passportExpiry);
    if (compareDates(dob, today) >= 0 || compareDates(dob, addMonths(today, -12 * 120)) < 0)
      fieldError(400, "VALIDATION_ERROR", "applicant.dateOfBirth", "Date of birth is not plausible");
    Date reference = slotDate;
    if (!in.travelDate.empty()) {
      const Date travel = *parseDate(in.travelDate);
      if (compareDates(travel, slotDate) < 0 || compareDates(travel, addDays(slotDate, 365)) > 0)
        fieldError(422, "VALIDATION_ERROR", "travelDate", "Travel date must be within one year after the appointment");
      reference = travel;
    }
    if (compareDates(expiry, addMonths(reference, 6)) < 0)
      fieldError(422, "VALIDATION_ERROR", "applicant.passportExpiry", "Passport must be valid for at least 6 months");

    NewBooking nb;
    for (int attempt = 0; attempt < 5; ++attempt) {
      nb.reference = newReference();
      if (!repo::referenceExists(conn, nb.reference)) break;
      if (attempt == 4) throw std::runtime_error("could not generate a unique booking reference");
    }
    nb.status = "PaymentPending";
    nb.travelDate = in.travelDate;
    nb.userId = userId;
    nb.visaId = in.visaId;
    nb.slotId = in.slotId;
    nb.fee = visa->fee;

    repo::adjustBooked(conn, in.slotId, +1);
    bookingId = repo::insertBooking(conn, nb);
    repo::insertApplicant(conn, bookingId, in.applicant);
    repo::insertHistory(conn, bookingId, "", "Submitted", "Booking created", userId);
    repo::insertHistory(conn, bookingId, "Submitted", "PaymentPending", "Waiting for payment", 0);
    NotificationService::emit(conn, userId, bookingId, "Booking", "booking.created",
                              {{"reference", nb.reference}, {"date", slot->date}, {"time", slot->time.substr(0, 5)}});
    txn.commit();
  }
  const auto row = repo::bookingById(conn, bookingId);
  if (!row) throw std::runtime_error("new booking not found");
  return detail(conn, *row, true);
}

nlohmann::json BookingService::list(int userId) {
  auto lease = pool_.acquire();
  nlohmann::json arr = nlohmann::json::array();
  for (const BookingRow& b : repo::bookingsForUser(lease.conn(), userId)) arr.push_back(jsonio::bookingJson(b));
  return arr;
}

nlohmann::json BookingService::detail(nanodbc::connection& conn, const BookingRow& row, bool includeApplicant) {
  nlohmann::json j = jsonio::bookingJson(row);
  if (includeApplicant) {
    const auto a = repo::applicantFor(conn, row.id);
    j["applicant"] = a ? jsonio::applicantJson(*a) : nlohmann::json(nullptr);
  }
  j["timeline"] = jsonio::timelineJson(repo::timelineFor(conn, row.id));
  return j;
}

nlohmann::json BookingService::get(int bookingId, int requesterId, const std::string& role) {
  auto lease = pool_.acquire();
  const auto row = repo::bookingById(lease.conn(), bookingId);
  if (!row || !canSee(*row, requesterId, role)) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");
  return detail(lease.conn(), *row, true);
}

nlohmann::json BookingService::cancel(int bookingId, int requesterId, const std::string& role) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  {
    nanodbc::transaction txn(conn);
    const auto b = repo::lockBooking(conn, bookingId);
    if (!b || (b->userId != requesterId && role != "Admin")) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");
    if (!status::isCancellable(b->status))
      throw ApiError(409, "INVALID_STATUS", "A booking with status " + b->status + " cannot be cancelled");
    StatusService::transition(conn, *b, "Cancelled",
                              std::string("Cancelled by ") + (b->userId == requesterId ? "the applicant" : "an administrator"),
                              requesterId, /*notifyUser=*/true);
    repo::releaseSlot(conn, b->slotId);
    txn.commit();
  }
  const auto row = repo::bookingById(conn, bookingId);
  if (!row) throw std::runtime_error("booking disappeared");
  return detail(conn, *row, true);
}

nlohmann::json BookingService::reschedule(int bookingId, int requesterId, const std::string& role, int newSlotId) {
  if (newSlotId < 1) fieldError(400, "VALIDATION_ERROR", "slotId", "slotId must be a positive integer");
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  {
    nanodbc::transaction txn(conn);
    const auto b = repo::lockBooking(conn, bookingId);
    if (!b || (b->userId != requesterId && role != "Admin")) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");
    if (!status::isReschedulable(b->status))
      throw ApiError(409, "INVALID_STATUS", "A booking with status " + b->status + " cannot be rescheduled");
    if (newSlotId == b->slotId) throw ApiError(400, "SAME_SLOT", "The booking is already on this slot");

    // Lock both slots in ascending id order so two concurrent reschedules cannot deadlock.
    const int first = std::min(b->slotId, newSlotId), second = std::max(b->slotId, newSlotId);
    repo::lockSlot(conn, first);
    repo::lockSlot(conn, second);
    const auto target = repo::lockSlot(conn, newSlotId);  // already locked: re-reads the current counters
    if (!target) throw ApiError(404, "SLOT_NOT_FOUND", "Appointment slot not found");
    const auto visa = repo::visaById(conn, b->visaId);
    if (!visa) throw ApiError(404, "VISA_NOT_FOUND", "Visa not found");
    if (target->visaTypeId != visa->typeId) throw ApiError(422, "SLOT_VISA_MISMATCH", "This slot is not for the booked visa type");
    if (!target->inFuture) throw ApiError(422, "SLOT_IN_PAST", "This appointment time has already passed");
    if (target->booked >= target->capacity) throw ApiError(409, "SLOT_FULL", "This appointment slot is full");

    repo::adjustBooked(conn, newSlotId, +1);
    repo::releaseSlot(conn, b->slotId);
    repo::updateBookingSlot(conn, bookingId, newSlotId);
    repo::insertHistory(conn, bookingId, b->status, b->status, "Appointment rescheduled", requesterId);
    NotificationService::emit(conn, b->userId, bookingId, "Booking", "booking.rescheduled",
                              {{"reference", b->reference}, {"date", target->date}, {"time", target->time.substr(0, 5)}});
    txn.commit();
  }
  const auto row = repo::bookingById(conn, bookingId);
  if (!row) throw std::runtime_error("booking disappeared");
  return detail(conn, *row, true);
}

nlohmann::json BookingService::changeStatus(int bookingId, const std::string& to, const std::string& note, int adminId) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  {
    nanodbc::transaction txn(conn);
    const auto b = repo::lockBooking(conn, bookingId);
    if (!b) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");
    StatusService::transition(conn, *b, to, note, adminId, /*notifyUser=*/true);  // checks the workflow rules
    if (to == "Cancelled") repo::releaseSlot(conn, b->slotId);                    // a cancelled booking frees its slot
    txn.commit();
  }
  const auto row = repo::bookingById(conn, bookingId);
  if (!row) throw std::runtime_error("booking disappeared");
  return detail(conn, *row, true);
}

nlohmann::json BookingService::track(const std::string& referenceInput) {
  const std::string ref = validation::toUpperAscii(validation::trim(referenceInput));
  bool shapeOk = ref.size() >= 6 && ref.size() <= 20;
  for (char c : ref) shapeOk = shapeOk && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-');
  if (!shapeOk) throw ApiError(404, "BOOKING_NOT_FOUND", "No booking found for this reference");
  auto lease = pool_.acquire();
  const auto row = repo::bookingByReference(lease.conn(), ref);
  if (!row) throw ApiError(404, "BOOKING_NOT_FOUND", "No booking found for this reference");

  nlohmann::json j;  // deliberately small: no names, passport data, fees or user ids
  j["reference"] = row->reference;
  j["status"] = row->status;
  j["updatedAt"] = row->updatedAt + "Z";
  j["visa"] = {{"country", {{"nameEn", row->countryNameEn}, {"nameAr", row->countryNameAr}}},
               {"visaType", {{"nameEn", row->typeNameEn}, {"nameAr", row->typeNameAr}}}};
  j["appointment"] = {{"date", row->slotDate}, {"time", row->slotTime.substr(0, 5)},
                      {"center", {{"nameEn", row->centerNameEn}, {"nameAr", row->centerNameAr}}},
                      {"city", {{"nameEn", row->cityNameEn}, {"nameAr", row->cityNameAr}}}};
  j["timeline"] = jsonio::timelineJson(repo::timelineFor(lease.conn(), row->id));
  return j;
}
