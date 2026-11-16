#include "services/notification_service.hpp"

#include "core/api_error.hpp"
#include "models/json_io.hpp"
#include "repositories/repositories.hpp"

void NotificationService::emit(nanodbc::connection& conn, int userId, int bookingId, const std::string& category,
                               const std::string& event, const notify::Params& params) {
  const auto user = repo::userById(conn, userId);
  if (!user) return;
  nlohmann::json body = nlohmann::json::object();
  for (const auto& kv : params) body[kv.first] = kv.second;
  repo::insertNotification(conn, userId, category, event, body.dump(), bookingId);
  const notify::EmailText mail = notify::renderEmail(event, params, user->language);
  repo::insertEmail(conn, user->email, mail.subject, mail.body);
}

nlohmann::json NotificationService::list(int userId, int limit, bool unreadOnly) {
  auto lease = pool_.acquire();
  nlohmann::json items = nlohmann::json::array();
  for (const NotificationRow& n : repo::notificationsFor(lease.conn(), userId, limit, unreadOnly)) items.push_back(jsonio::notificationJson(n));
  nlohmann::json out;
  out["unread"] = repo::unreadCount(lease.conn(), userId);
  out["items"] = items;
  return out;
}

int NotificationService::unread(int userId) {
  auto lease = pool_.acquire();
  return repo::unreadCount(lease.conn(), userId);
}

nlohmann::json NotificationService::markRead(int notificationId, int userId) {
  auto lease = pool_.acquire();
  if (!repo::markNotificationRead(lease.conn(), notificationId, userId))
    throw ApiError(404, "NOTIFICATION_NOT_FOUND", "Notification not found");
  nlohmann::json j;
  j["id"] = notificationId;
  j["isRead"] = true;
  j["unread"] = repo::unreadCount(lease.conn(), userId);
  return j;
}

int NotificationService::markAllRead(int userId) {
  auto lease = pool_.acquire();
  return repo::markAllNotificationsRead(lease.conn(), userId);
}
