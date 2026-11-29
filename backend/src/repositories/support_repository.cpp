#include "repositories/support_repository.hpp"

#include "db/json_rows.hpp"
#include "db/query.hpp"

namespace repo {
namespace {

using db::Query;
using nlohmann::json;

std::string N(const std::string& expr) { return db::nvarcharOut(expr); }

const char* kSessionSpec = "i:id,i:userId,s:status,s:language,s:createdAt,s:escalatedAt,s:closedAt,i:ticketId,i:agentId,n:subject,s:ticketStatus,i:bookingId,s:bookingReference,n:userName,n:agentName,i:rating,n:notes";

std::string sessionSelect(bool lock) {
  return "SELECT s.SessionId, s.UserId, s.Status, s.Language, CONVERT(VARCHAR(19), s.CreatedAt, 126), ISNULL(CONVERT(VARCHAR(19), s.EscalatedAt, 126), ''), "
         "ISNULL(CONVERT(VARCHAR(19), s.ClosedAt, 126), ''), t.TicketId, ISNULL(t.AssignedAgentId, 0), " + N("t.Subject") + ", t.Status, ISNULL(t.BookingId, 0), "
         "ISNULL(b.ReferenceCode, ''), " + N("u.FullName") + ", " + N("a.FullName") + ", ISNULL(t.Rating, 0), " + N("t.InternalNotes") +
         std::string(" FROM dbo.ChatSessions s ") + (lock ? "WITH (UPDLOCK, HOLDLOCK) " : "") +
         "JOIN dbo.SupportTickets t ON t.SessionId = s.SessionId JOIN dbo.Users u ON u.UserId = s.UserId "
         "LEFT JOIN dbo.Users a ON a.UserId = t.AssignedAgentId LEFT JOIN dbo.Bookings b ON b.BookingId = t.BookingId";
}

int firstInt(Query& q) {
  auto r = q.run();
  if (!r.next()) throw std::runtime_error("insert returned no id");
  return r.get<int>(0);
}

}  // namespace

std::optional<json> supportSession(nanodbc::connection& conn, int sessionId, bool lockForUpdate) {
  Query q(conn, sessionSelect(lockForUpdate) + " WHERE s.SessionId = ?");
  q.i(sessionId);
  const json rows = db::queryJson(q, kSessionSpec);
  if (!rows.is_array() || rows.empty()) return std::nullopt;
  return rows.at(0);
}

int activeSupportSessionId(nanodbc::connection& conn, int userId, bool lockForUpdate) {
  Query q(conn, std::string("SELECT TOP 1 SessionId FROM dbo.ChatSessions ") + (lockForUpdate ? "WITH (UPDLOCK, HOLDLOCK) " : "") +
                    "WHERE UserId = ? AND Status IN ('Escalated', 'HumanActive') ORDER BY SessionId DESC");
  q.i(userId);
  auto r = q.run();
  return r.next() ? r.get<int>(0) : 0;
}

int createSupportSession(nanodbc::connection& conn, int userId, const std::string& language) {
  Query q(conn, "INSERT INTO dbo.ChatSessions (UserId, Language, Status, EscalatedAt) OUTPUT INSERTED.SessionId VALUES (?, ?, 'Escalated', SYSUTCDATETIME())");
  q.i(userId).s(language);
  return firstInt(q);
}

int createSupportTicket(nanodbc::connection& conn, int sessionId, int userId, int bookingId, const std::string& subject, const std::string& reason) {
  Query q(conn, "INSERT INTO dbo.SupportTickets (SessionId, UserId, BookingId, Subject, Status, EscalationReason) OUTPUT INSERTED.TicketId VALUES (?, ?, ?, " + db::nlit(subject) +
                    ", 'Open', " + db::nlit(reason) + ")");
  q.i(sessionId).i(userId);
  if (bookingId == 0) q.null(); else q.i(bookingId);
  return firstInt(q);
}

int addSupportMessage(nanodbc::connection& conn, int sessionId, const std::string& sender, const std::string& text, const std::string& provider) {
  Query q(conn, "INSERT INTO dbo.ChatMessages (SessionId, Sender, MessageText, Provider) OUTPUT INSERTED.MessageId VALUES (?, ?, " + db::nlit(text) + ", ?)");
  q.i(sessionId).s(sender);
  if (provider.empty()) q.null(); else q.s(provider);
  return firstInt(q);
}

json supportMessagesAfter(nanodbc::connection& conn, int sessionId, int afterId, int limit) {
  if (limit < 1) limit = 1;
  if (limit > 200) limit = 200;
  Query q(conn, "SELECT TOP (" + std::to_string(limit) + ") MessageId, Sender, " + N("MessageText") + ", CONVERT(VARCHAR(19), CreatedAt, 126), ISNULL(Provider, '') "
                "FROM dbo.ChatMessages WHERE SessionId = ? AND MessageId > ? ORDER BY MessageId");
  q.i(sessionId).i(afterId);
  return db::queryJson(q, "i:id,s:sender,n:text,s:createdAt,s:provider");
}

std::string lastSupportMessageSender(nanodbc::connection& conn, int sessionId) {
  Query q(conn, "SELECT TOP 1 Sender FROM dbo.ChatMessages WHERE SessionId = ? ORDER BY MessageId DESC");
  q.i(sessionId);
  auto r = q.run();
  return r.next() ? db::str(r, 0) : std::string();
}

bool claimSupportSession(nanodbc::connection& conn, int sessionId, int agentId) {
  Query q(conn, "UPDATE dbo.ChatSessions SET Status = 'HumanActive' WHERE SessionId = ? AND Status = 'Escalated'");
  q.i(sessionId);
  if (q.run().affected_rows() == 0) return false;
  Query t(conn, "UPDATE dbo.SupportTickets SET Status = 'Assigned', AssignedAgentId = ?, UpdatedAt = SYSUTCDATETIME() WHERE SessionId = ?");
  t.i(agentId).i(sessionId);
  t.run();
  return true;
}

void closeSupportSession(nanodbc::connection& conn, int sessionId, int rating, const std::string& comment) {
  Query s(conn, "UPDATE dbo.ChatSessions SET Status = 'Closed', ClosedAt = SYSUTCDATETIME() WHERE SessionId = ?");
  s.i(sessionId);
  s.run();
  Query t(conn, "UPDATE dbo.SupportTickets SET Status = CASE WHEN AssignedAgentId IS NULL THEN 'Closed' ELSE 'Resolved' END, Rating = ?, RatingComment = " +
                    db::nlitOrNull(comment) + ", ResolvedAt = SYSUTCDATETIME(), UpdatedAt = SYSUTCDATETIME() WHERE SessionId = ?");
  if (rating == 0) t.null(); else t.i(rating);
  t.i(sessionId);
  t.run();
}

void setSupportNotes(nanodbc::connection& conn, int sessionId, const std::string& notes) {
  Query q(conn, "UPDATE dbo.SupportTickets SET InternalNotes = " + db::nlitOrNull(notes) + ", UpdatedAt = SYSUTCDATETIME() WHERE SessionId = ?");
  q.i(sessionId);
  q.run();
}

int supportQueuePosition(nanodbc::connection& conn, int sessionId) {
  Query q(conn, "SELECT COUNT(*) FROM dbo.ChatSessions WHERE Status = 'Escalated' AND (EscalatedAt < (SELECT EscalatedAt FROM dbo.ChatSessions WHERE SessionId = ?) "
                "OR (EscalatedAt = (SELECT EscalatedAt FROM dbo.ChatSessions WHERE SessionId = ?) AND SessionId <= ?))");
  q.i(sessionId).i(sessionId).i(sessionId);
  auto r = q.run();
  return r.next() ? r.get<int>(0) : 0;
}

json supportInbox(nanodbc::connection& conn, const std::string& scope, int agentId, bool isAdmin) {
  std::string where, order, top = "50";
  const std::string me = std::to_string(agentId);
  if (scope == "waiting") {
    where = "s.Status = 'Escalated'";
    order = "s.EscalatedAt ASC, s.SessionId ASC";  // first come, first served
  } else if (scope == "mine") {
    where = "s.Status = 'HumanActive' AND " + std::string(isAdmin ? "1 = 1" : "t.AssignedAgentId = " + me);
    order = "ISNULL((SELECT MAX(m2.CreatedAt) FROM dbo.ChatMessages m2 WHERE m2.SessionId = s.SessionId), s.CreatedAt) DESC";
  } else {
    where = "s.Status = 'Closed' AND " + std::string(isAdmin ? "1 = 1" : "t.AssignedAgentId = " + me);
    order = "s.ClosedAt DESC";
    top = "30";
  }
  Query q(conn, "SELECT TOP (" + top + ") s.SessionId, s.Status, s.Language, CONVERT(VARCHAR(19), s.CreatedAt, 126), ISNULL(CONVERT(VARCHAR(19), s.EscalatedAt, 126), ''), "
                "ISNULL(CONVERT(VARCHAR(19), s.ClosedAt, 126), ''), " + N("t.Subject") + ", " + N("u.FullName") + ", " + N("a.FullName") + ", ISNULL(b.ReferenceCode, ''), "
                "ISNULL(t.Rating, 0), (SELECT COUNT(*) FROM dbo.ChatMessages m WHERE m.SessionId = s.SessionId), " +
                N("(SELECT TOP 1 LEFT(m3.MessageText, 80) FROM dbo.ChatMessages m3 WHERE m3.SessionId = s.SessionId ORDER BY m3.MessageId DESC)") + ", "
                "ISNULL(CONVERT(VARCHAR(19), (SELECT MAX(m4.CreatedAt) FROM dbo.ChatMessages m4 WHERE m4.SessionId = s.SessionId), 126), '') "
                "FROM dbo.ChatSessions s JOIN dbo.SupportTickets t ON t.SessionId = s.SessionId JOIN dbo.Users u ON u.UserId = s.UserId "
                "LEFT JOIN dbo.Users a ON a.UserId = t.AssignedAgentId LEFT JOIN dbo.Bookings b ON b.BookingId = t.BookingId WHERE " + where + " ORDER BY " + order);
  return db::queryJson(q, "i:id,s:status,s:language,s:createdAt,s:escalatedAt,s:closedAt,n:subject,n:userName,n:agentName,s:bookingReference,i:rating,i:messageCount,n:lastMessage,s:lastMessageAt");
}

void setAgentOnline(nanodbc::connection& conn, int agentId, bool online) {
  Query u(conn, "UPDATE dbo.AgentAvailability SET IsOnline = ?, LastSeenAt = SYSUTCDATETIME() WHERE AgentId = ?");
  u.i(online ? 1 : 0).i(agentId);
  if (u.run().affected_rows() > 0) return;
  Query i(conn, "INSERT INTO dbo.AgentAvailability (AgentId, IsOnline, LastSeenAt) VALUES (?, ?, SYSUTCDATETIME())");
  i.i(agentId).i(online ? 1 : 0);
  i.run();
}

bool isAgentOnline(nanodbc::connection& conn, int agentId) {
  Query q(conn, "SELECT IsOnline FROM dbo.AgentAvailability WHERE AgentId = ?");
  q.i(agentId);
  auto r = q.run();
  return r.next() && r.get<int>(0) != 0;
}

void touchAgent(nanodbc::connection& conn, int agentId) {
  Query q(conn, "UPDATE dbo.AgentAvailability SET LastSeenAt = SYSUTCDATETIME() WHERE AgentId = ? AND IsOnline = 1");
  q.i(agentId);
  q.run();
}

json supportStatus(nanodbc::connection& conn) {
  // "online" = switched on and seen in the last two minutes (an agent who closed the browser does not count)
  Query q(conn, "SELECT (SELECT COUNT(*) FROM dbo.AgentAvailability WHERE IsOnline = 1 AND LastSeenAt >= DATEADD(MINUTE, -2, SYSUTCDATETIME())), "
                "(SELECT COUNT(*) FROM dbo.ChatSessions WHERE Status = 'Escalated')");
  const json rows = db::queryJson(q, "i:agentsOnline,i:waiting");
  return rows.is_array() && !rows.empty() ? rows.at(0) : json::object();
}

}  // namespace repo
