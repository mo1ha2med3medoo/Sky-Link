#include <stdexcept>

#include "db/query.hpp"
#include "repositories/repositories.hpp"

namespace repo {
namespace {
using db::Query;
std::string N(const std::string& expr) { return db::nvarcharOut(expr); }
}  // namespace

// ------------------------------------------------------------------ payments
int insertPayment(nanodbc::connection& conn, const NewPayment& p) {
  Query q(conn,
          "INSERT INTO dbo.Payments (BookingId, Amount, Currency, Method, CardLast4, Status, ProviderRef, FailureReason) "
          "OUTPUT INSERTED.PaymentId VALUES (?, ?, ?, 'SimulatedCard', ?, ?, ?, ?)");
  q.i(p.bookingId).d(p.amount).s(p.currency).s(p.cardLast4).s(p.status).s(p.providerRef);
  if (p.failureReason.empty()) q.null(); else q.s(p.failureReason);
  auto r = q.run();
  if (!r.next()) throw std::runtime_error("insert payment returned no id");
  return r.get<int>(0);
}

std::vector<PaymentRow> paymentsForBooking(nanodbc::connection& conn, int bookingId) {
  Query q(conn,
          "SELECT PaymentId, BookingId, CAST(Amount AS FLOAT), Currency, Method, CardLast4, Status, ProviderRef, "
          "FailureReason, CONVERT(VARCHAR(19), CreatedAt, 126) FROM dbo.Payments WHERE BookingId = ? "
          "ORDER BY CreatedAt DESC, PaymentId DESC");
  q.i(bookingId);
  auto r = q.run();
  std::vector<PaymentRow> out;
  while (r.next()) {
    PaymentRow p;
    p.id = db::num(r, 0);
    p.bookingId = db::num(r, 1);
    p.amount = db::dbl(r, 2);
    p.currency = db::str(r, 3);
    p.method = db::str(r, 4);
    p.cardLast4 = db::str(r, 5);
    p.status = db::str(r, 6);
    p.providerRef = db::str(r, 7);
    p.failureReason = db::str(r, 8);
    p.createdAt = db::str(r, 9);
    out.push_back(p);
  }
  return out;
}

// ------------------------------------------------------------------ notifications
void insertNotification(nanodbc::connection& conn, int userId, const std::string& category, const std::string& event,
                        const std::string& paramsJson, int bookingId) {
  Query q(conn, "INSERT INTO dbo.Notifications (UserId, NotificationType, Title, Body, BookingId) VALUES (?, ?, " +
                    db::nlit(event) + ", " + db::nlit(paramsJson) + ", ?)");
  q.i(userId).s(category);
  if (bookingId == 0) q.null(); else q.i(bookingId);
  q.run();
}

std::vector<NotificationRow> notificationsFor(nanodbc::connection& conn, int userId, int limit, bool unreadOnly) {
  if (limit < 1) limit = 1;
  if (limit > 200) limit = 200;
  Query q(conn, "SELECT TOP (" + std::to_string(limit) + ") NotificationId, NotificationType, " + N("Title") + ", " + N("Body") +
                    ", IsRead, BookingId, CONVERT(VARCHAR(19), CreatedAt, 126) FROM dbo.Notifications WHERE UserId = ?" +
                    (unreadOnly ? " AND IsRead = 0" : "") + " ORDER BY CreatedAt DESC, NotificationId DESC");
  q.i(userId);
  auto r = q.run();
  std::vector<NotificationRow> out;
  while (r.next()) {
    NotificationRow n;
    n.id = db::num(r, 0);
    n.category = db::str(r, 1);
    n.event = db::ntext(r, 2);
    n.body = db::ntext(r, 3);
    n.isRead = db::num(r, 4) != 0;
    n.bookingId = db::num(r, 5);
    n.createdAt = db::str(r, 6);
    out.push_back(n);
  }
  return out;
}

int unreadCount(nanodbc::connection& conn, int userId) {
  Query q(conn, "SELECT COUNT(*) FROM dbo.Notifications WHERE UserId = ? AND IsRead = 0");
  q.i(userId);
  auto r = q.run();
  return r.next() ? db::num(r, 0) : 0;
}

bool markNotificationRead(nanodbc::connection& conn, int notificationId, int userId) {
  Query q(conn, "UPDATE dbo.Notifications SET IsRead = 1 WHERE NotificationId = ? AND UserId = ?");
  q.i(notificationId).i(userId);
  return q.run().affected_rows() > 0;
}

int markAllNotificationsRead(nanodbc::connection& conn, int userId) {
  Query q(conn, "UPDATE dbo.Notifications SET IsRead = 1 WHERE UserId = ? AND IsRead = 0");
  q.i(userId);
  return static_cast<int>(q.run().affected_rows());
}

// The e-mail is simulated: it is written to the outbox as already "sent" and nothing leaves the server.
void insertEmail(nanodbc::connection& conn, const std::string& to, const std::string& subject, const std::string& body) {
  Query q(conn, "INSERT INTO dbo.EmailOutbox (ToEmail, Subject, Body, Status, SentAt) VALUES (?, " + db::nlit(subject) + ", " +
                    db::nlit(body) + ", 'Sent', SYSUTCDATETIME())");
  q.s(to);
  q.run();
}

// ------------------------------------------------------------------ reminders
std::vector<ReminderRow> dueReminders(nanodbc::connection& conn, int hours) {
  if (hours < 1) hours = 1;
  if (hours > 720) hours = 720;
  const std::string h = std::to_string(hours);
  Query q(conn,
          "SELECT b.BookingId, b.UserId, b.ReferenceCode, s.SlotId, CONVERT(VARCHAR(10), s.SlotDate, 23), "
          "CONVERT(VARCHAR(8), s.SlotTime, 108) FROM dbo.Bookings b JOIN dbo.Slots s ON s.SlotId = b.SlotId "
          "WHERE b.Status IN ('Paid', 'DocumentsUnderReview', 'AdditionalDocumentsRequired', 'AppointmentConfirmed') "
          "AND CAST(s.SlotDate AS DATETIME) + CAST(s.SlotTime AS DATETIME) > GETDATE() "
          "AND CAST(s.SlotDate AS DATETIME) + CAST(s.SlotTime AS DATETIME) <= DATEADD(HOUR, " + h + ", GETDATE()) "
          "AND NOT EXISTS (SELECT 1 FROM dbo.Notifications n WHERE n.BookingId = b.BookingId "
          "AND n.Title = N'reminder.appointment' AND n.Body LIKE '%\"slotId\":\"' + CAST(s.SlotId AS VARCHAR(12)) + '\"%') "
          "ORDER BY s.SlotDate, s.SlotTime, b.BookingId");
  auto r = q.run();
  std::vector<ReminderRow> out;
  while (r.next()) {
    ReminderRow x;
    x.bookingId = db::num(r, 0);
    x.userId = db::num(r, 1);
    x.reference = db::str(r, 2);
    x.slotId = db::num(r, 3);
    x.date = db::str(r, 4);
    x.time = db::str(r, 5);
    out.push_back(x);
  }
  return out;
}

}  // namespace repo
