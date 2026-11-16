#include "services/status_service.hpp"

#include "core/api_error.hpp"
#include "repositories/repositories.hpp"
#include "services/notification_service.hpp"
#include "services/status_rules.hpp"

void StatusService::transition(nanodbc::connection& conn, const BookingLock& booking, const std::string& to,
                               const std::string& note, int changedBy, bool notifyUser) {
  if (!status::isKnown(to)) {
    nlohmann::json details = nlohmann::json::array();
    nlohmann::json item;
    item["field"] = "status";
    item["message"] = "Unknown status";
    details.push_back(item);
    throw ApiError(400, "VALIDATION_ERROR", "Unknown status", details);
  }
  if (!status::canTransition(booking.status, to)) {
    nlohmann::json allowed = nlohmann::json::array();
    for (const auto& s : status::next(booking.status)) allowed.push_back(s);
    nlohmann::json details;
    details["from"] = booking.status;
    details["to"] = to;
    details["allowed"] = allowed;
    throw ApiError(409, "INVALID_TRANSITION", "A booking cannot move from " + booking.status + " to " + to, details);
  }
  repo::updateBookingStatus(conn, booking.id, to);
  repo::insertHistory(conn, booking.id, booking.status, to, note, changedBy);
  if (notifyUser) {
    notify::Params params = {{"reference", booking.reference}, {"status", to}};
    if (!note.empty()) params["note"] = note;
    NotificationService::emit(conn, booking.userId, booking.id, "Status", "status." + to, params);
  }
}
