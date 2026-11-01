#pragma once
#include <string>

#include <nlohmann/json.hpp>

#include "db/pool.hpp"
#include "models/models.hpp"

struct CreateBookingInput {
  int visaId = 0;
  int slotId = 0;
  std::string travelDate;  // optional "YYYY-MM-DD"
  ApplicantRow applicant;
};

class BookingService {
 public:
  explicit BookingService(db::ConnectionPool& pool) : pool_(pool) {}

  CreateBookingInput parseCreate(const nlohmann::json& body);  // field-level validation, throws ApiError(400)

  // Everything below returns the booking as JSON. `role` is the caller's role from the token.
  nlohmann::json create(int userId, const CreateBookingInput& input);
  nlohmann::json list(int userId);
  nlohmann::json get(int bookingId, int requesterId, const std::string& role);
  nlohmann::json cancel(int bookingId, int requesterId, const std::string& role);
  nlohmann::json reschedule(int bookingId, int requesterId, const std::string& role, int newSlotId);
  nlohmann::json track(const std::string& reference);  // public: no personal data

 private:
  nlohmann::json detail(nanodbc::connection& conn, const BookingRow& row, bool includeApplicant);
  db::ConnectionPool& pool_;
};
