#pragma once
#include <string>

#include <nlohmann/json.hpp>

#include "db/pool.hpp"
#include "services/booking_service.hpp"

struct PayInput {
  int bookingId = 0;
  std::string cardNumber, cardHolder, expiry, cvc;  // used for this request only, never stored or logged
};

class PaymentService {
 public:
  PaymentService(db::ConnectionPool& pool, BookingService& bookings) : pool_(pool), bookings_(bookings) {}

  PayInput parse(const nlohmann::json& body);  // field-level validation, throws ApiError(400)

  // Charges the (simulated) card. The booking must be the caller's and in status PaymentPending.
  // Returns { success, payment, booking }; a declined card is a normal result (success = false), and the
  // failed attempt is recorded. Only the last four digits of the card are kept.
  nlohmann::json pay(int userId, const PayInput& input);

  // { booking, payments } for the owner, an admin or a support agent.
  nlohmann::json forBooking(int bookingId, int requesterId, const std::string& role);

 private:
  db::ConnectionPool& pool_;
  BookingService& bookings_;
};
