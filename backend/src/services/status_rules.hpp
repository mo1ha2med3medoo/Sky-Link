#pragma once
// The booking status workflow. Pure logic (no database), shared by every service that changes a status.
//
//   Submitted -> PaymentPending -> Paid -> DocumentsUnderReview -> AppointmentConfirmed -> Approved
//                                              |   ^                      |
//                                              v   |                      +-> Rejected
//                               AdditionalDocumentsRequired -> Rejected
//   Any state that is not final can go to Cancelled. Approved, Rejected and Cancelled are final.
#include <string>
#include <vector>

namespace status {

inline const std::vector<std::string>& all() {
  static const std::vector<std::string> v = {"Submitted", "PaymentPending", "Paid", "DocumentsUnderReview",
                                             "AdditionalDocumentsRequired", "AppointmentConfirmed", "Approved",
                                             "Rejected", "Cancelled"};
  return v;
}

inline bool isKnown(const std::string& s) {
  for (const auto& x : all())
    if (x == s) return true;
  return false;
}

// The statuses a booking in `from` may move to next.
inline std::vector<std::string> next(const std::string& from) {
  if (from == "Submitted") return {"PaymentPending", "Cancelled"};
  if (from == "PaymentPending") return {"Paid", "Cancelled"};
  if (from == "Paid") return {"DocumentsUnderReview", "Cancelled"};
  if (from == "DocumentsUnderReview") return {"AdditionalDocumentsRequired", "AppointmentConfirmed", "Rejected", "Cancelled"};
  if (from == "AdditionalDocumentsRequired") return {"DocumentsUnderReview", "Rejected", "Cancelled"};
  if (from == "AppointmentConfirmed") return {"Approved", "Rejected", "Cancelled"};
  return {};  // Approved, Rejected, Cancelled and unknown values
}

inline bool canTransition(const std::string& from, const std::string& to) {
  for (const auto& x : next(from))
    if (x == to) return true;
  return false;
}

inline bool isFinal(const std::string& s) { return isKnown(s) && next(s).empty(); }
inline bool isCancellable(const std::string& s) { return canTransition(s, "Cancelled"); }

// Moving the appointment is allowed until the booking is decided (and only once it is awaiting payment or later).
inline bool isReschedulable(const std::string& s) {
  return s == "PaymentPending" || s == "Paid" || s == "DocumentsUnderReview" || s == "AdditionalDocumentsRequired" ||
         s == "AppointmentConfirmed";
}

}  // namespace status
