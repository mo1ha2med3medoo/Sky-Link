#include "services/payment_service.hpp"

#include <iomanip>
#include <sstream>

#include "core/api_error.hpp"
#include "core/crypto.hpp"
#include "core/json_util.hpp"
#include "core/validation.hpp"
#include "core/validation_error.hpp"
#include "models/json_io.hpp"
#include "repositories/repositories.hpp"
#include "services/notification_service.hpp"
#include "services/payment_gateway.hpp"
#include "services/status_service.hpp"

namespace {

std::string money(double amount) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(2) << amount;
  return out.str();
}

}  // namespace

PayInput PaymentService::parse(const nlohmann::json& body) {
  validation::Validator v;
  PayInput in;
  bool bad = false;
  const auto id = jsonInteger(body, "bookingId", bad);
  if (bad || !id || *id < 1 || *id > 1000000000) v.add("bookingId", "bookingId must be a positive integer");
  else in.bookingId = static_cast<int>(*id);

  in.cardNumber = jsonString(body, "cardNumber");
  in.cardHolder = validation::trim(jsonString(body, "cardHolder"));
  in.expiry = validation::trim(jsonString(body, "expiry"));
  in.cvc = validation::trim(jsonString(body, "cvc"));

  const std::string digits = gateway::normalizeCardNumber(in.cardNumber);
  if (!gateway::luhnValid(digits)) v.add("cardNumber", "Enter a valid card number");
  if (!validation::isValidPersonName(in.cardHolder)) v.add("cardHolder", "Enter the name on the card");
  if (!gateway::parseExpiry(in.expiry)) v.add("expiry", "Expiry must look like MM/YY");
  if (!gateway::isCvc(in.cvc)) v.add("cvc", "Security code must be 3 or 4 digits");
  ensureValid(v);
  return in;
}

nlohmann::json PaymentService::pay(int userId, const PayInput& in) {
  const std::string digits = gateway::normalizeCardNumber(in.cardNumber);
  const gateway::Expiry expiry = *gateway::parseExpiry(in.expiry);
  const std::string last4 = digits.substr(digits.size() - 4);

  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  const repo::DbNow now = repo::now(conn);
  const auto today = validation::parseDate(now.date);
  if (!today) throw std::runtime_error("database returned an unreadable date");

  bool success = false;
  {
    nanodbc::transaction txn(conn);
    // The booking row stays locked until commit: two payments for the same booking cannot both succeed.
    const auto locked = repo::lockBooking(conn, in.bookingId);
    if (!locked || locked->userId != userId) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");
    if (locked->status != "PaymentPending")
      throw ApiError(409, locked->status == "Paid" ? "ALREADY_PAID" : "INVALID_STATUS",
                     locked->status == "Paid" ? "This booking is already paid"
                                              : "A booking with status " + locked->status + " cannot be paid");
    const auto row = repo::bookingById(conn, in.bookingId);
    if (!row) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");

    const gateway::Result result = gateway::charge(digits, expiry, in.cvc, today->year, today->month);
    success = result.approved;

    NewPayment payment;
    payment.bookingId = in.bookingId;
    payment.amount = row->fee;
    payment.currency = row->currency;
    payment.cardLast4 = last4;
    payment.status = success ? "Success" : "Failed";
    payment.providerRef = "SIM-" + [] {
      std::string hex = crypto::toHex(crypto::randomBytes(5));
      for (char& c : hex) c = static_cast<char>(c >= 'a' && c <= 'f' ? c - 32 : c);
      return hex;
    }();
    payment.failureReason = result.reason;
    repo::insertPayment(conn, payment);

    if (success) {
      StatusService::transition(conn, *locked, "Paid", "Payment received (simulated)", userId, /*notifyUser=*/false);
      NotificationService::emit(conn, userId, in.bookingId, "Payment", "payment.success",
                                {{"reference", locked->reference}, {"amount", money(row->fee)}, {"currency", row->currency},
                                 {"last4", last4}, {"providerRef", payment.providerRef}});
    } else {
      repo::insertHistory(conn, in.bookingId, locked->status, locked->status, "Payment failed (simulated): " + result.reason, userId);
      NotificationService::emit(conn, userId, in.bookingId, "Payment", "payment.failed",
                                {{"reference", locked->reference}, {"reason", result.reason}});
    }
    txn.commit();
  }

  nlohmann::json out;
  out["success"] = success;
  const auto payments = repo::paymentsForBooking(conn, in.bookingId);
  out["payment"] = payments.empty() ? nlohmann::json(nullptr) : jsonio::paymentJson(payments.front());
  out["booking"] = bookings_.get(in.bookingId, userId, "User");
  return out;
}

nlohmann::json PaymentService::forBooking(int bookingId, int requesterId, const std::string& role) {
  nlohmann::json out;
  out["booking"] = bookings_.get(bookingId, requesterId, role);  // throws 404 when the caller may not see it
  auto lease = pool_.acquire();
  nlohmann::json arr = nlohmann::json::array();
  for (const PaymentRow& p : repo::paymentsForBooking(lease.conn(), bookingId)) arr.push_back(jsonio::paymentJson(p));
  out["payments"] = arr;
  return out;
}
