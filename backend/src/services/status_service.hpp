#pragma once
#include <string>

#include <nanodbc/nanodbc.h>

#include "models/models.hpp"

class StatusService {
 public:
  // The only place where a booking's status is changed. Call it inside the caller's transaction, after
  // repo::lockBooking() (which gives `booking`). It checks the workflow (status_rules.hpp), updates the
  // status, writes the history row, and - when `notifyUser` is true - creates the notification and e-mail.
  // Throws 409 INVALID_TRANSITION when the move is not allowed.
  static void transition(nanodbc::connection& conn, const BookingLock& booking, const std::string& to,
                         const std::string& note, int changedBy, bool notifyUser);
};
