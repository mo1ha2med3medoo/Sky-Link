#pragma once
#include <string>

#include <nlohmann/json.hpp>

#include "db/pool.hpp"
#include "services/notification_text.hpp"

class NotificationService {
 public:
  explicit NotificationService(db::ConnectionPool& pool) : pool_(pool) {}

  // Creates the in-app notification and the simulated e-mail (in the user's preferred language).
  // Runs on the caller's connection, so inside a transaction it is saved or rolled back together with the change.
  static void emit(nanodbc::connection& conn, int userId, int bookingId, const std::string& category,
                   const std::string& event, const notify::Params& params);

  nlohmann::json list(int userId, int limit, bool unreadOnly);  // { unread, items }
  int unread(int userId);
  nlohmann::json markRead(int notificationId, int userId);      // 404 if it is not the user's
  int markAllRead(int userId);

 private:
  db::ConnectionPool& pool_;
};
