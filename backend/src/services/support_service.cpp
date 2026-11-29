#include "services/support_service.hpp"

#include "core/api_error.hpp"
#include "core/validation.hpp"
#include "core/validation_error.hpp"
#include "repositories/repositories.hpp"
#include "repositories/support_repository.hpp"
#include "services/notification_service.hpp"
#include "services/support_rules.hpp"

namespace {

using nlohmann::json;

support::SessionView viewOf(const json& row) {
  support::SessionView v;
  v.id = row["id"].get<int>();
  v.userId = row["userId"].get<int>();
  v.assignedAgentId = row["agentId"].get<int>();
  v.status = row["status"].get<std::string>();
  return v;
}

std::string utc(const std::string& iso) { return iso.empty() ? iso : iso + "Z"; }

json conversationJson(const json& row, bool staff, int queuePosition) {
  json c;
  c["id"] = row["id"].get<int>();
  c["status"] = row["status"].get<std::string>();
  c["language"] = row["language"].get<std::string>();
  c["subject"] = row["subject"].get<std::string>();
  c["createdAt"] = utc(row["createdAt"].get<std::string>());
  c["escalatedAt"] = utc(row["escalatedAt"].get<std::string>());
  c["closedAt"] = utc(row["closedAt"].get<std::string>());
  c["agentName"] = row["agentName"].get<std::string>();
  c["bookingReference"] = row["bookingReference"].get<std::string>();
  c["rating"] = row["rating"].get<int>();
  if (row["status"].get<std::string>() == "Escalated") c["queuePosition"] = queuePosition;
  if (staff) {  // what only the support team sees
    c["agentId"] = row["agentId"].get<int>();
    c["userName"] = row["userName"].get<std::string>();
    c["notes"] = row["notes"].get<std::string>();
  }
  return c;
}

json messageJson(const json& m, const std::string& agentName) {
  json out;
  out["id"] = m["id"].get<int>();
  out["sender"] = m["sender"].get<std::string>();
  out["createdAt"] = utc(m["createdAt"].get<std::string>());
  const std::string sender = m["sender"].get<std::string>();
  if (sender == "system") {
    const auto ev = support::decodeSystem(m["text"].get<std::string>());
    out["event"] = ev.first;
    out["arg"] = ev.second;
  } else {
    out["text"] = m["text"].get<std::string>();
    if (sender == "agent") out["agentName"] = agentName;
  }
  return out;
}

json messagesJson(const json& rows, const std::string& agentName) {
  json out = json::array();
  for (const auto& m : rows) out.push_back(messageJson(m, agentName));
  return out;
}

[[noreturn]] void denied() { throw ApiError(403, "FORBIDDEN", "You do not have access to this conversation"); }

}  // namespace

template <class F>
json SupportService::tx(F&& work) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  nanodbc::transaction txn(conn);
  json out = work(conn);
  txn.commit();
  return out;
}

json SupportService::status() {
  auto lease = pool_.acquire();
  return repo::supportStatus(lease.conn());
}

json SupportService::open(int userId, const std::string& language, const std::vector<ai::ChatMessage>& transcript, const std::string& firstMessage, int bookingId) {
  const std::string lang = language == "en" ? "en" : "ar";
  std::string error;
  std::string first = firstMessage.empty() ? std::string() : support::cleanMessage(firstMessage, error);
  if (!firstMessage.empty() && first.empty()) {
    validation::Validator v;
    v.add("message", error);
    ensureValid(v);
  }
  return tx([&](nanodbc::connection& conn) {
    if (bookingId != 0) {
      const auto booking = repo::bookingById(conn, bookingId);
      if (!booking || booking->userId != userId) throw ApiError(404, "BOOKING_NOT_FOUND", "Booking not found");
    }
    bool created = false;
    int sessionId = repo::activeSupportSessionId(conn, userId, true);  // one open conversation per applicant
    if (sessionId == 0) {
      created = true;
      sessionId = repo::createSupportSession(conn, userId, lang);
      std::string subject;
      std::vector<ai::ChatMessage> kept = ai::trimHistory(transcript, 12, support::kMaxMessageChars);
      for (const ai::ChatMessage& m : kept) {
        std::string e;
        const std::string text = support::cleanMessage(m.content, e);
        if (text.empty()) continue;
        if (subject.empty() && m.role == "user") subject = support::preview(text, 80);
        repo::addSupportMessage(conn, sessionId, m.role == "user" ? "user" : "bot", text, "");
      }
      if (subject.empty() && !first.empty()) subject = support::preview(first, 80);
      if (subject.empty()) subject = lang == "ar" ? "طلب دعم" : "Support request";
      repo::createSupportTicket(conn, sessionId, userId, bookingId, subject, "The applicant asked for a person");
    }
    if (!first.empty()) repo::addSupportMessage(conn, sessionId, "user", first, "");
    const json row = *repo::supportSession(conn, sessionId, false);
    json out;
    out["created"] = created;
    out["conversation"] = conversationJson(row, false, repo::supportQueuePosition(conn, sessionId));
    out["messages"] = messagesJson(repo::supportMessagesAfter(conn, sessionId, 0, 200), row["agentName"].get<std::string>());
    return out;
  });
}

json SupportService::current(int userId) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  json out;
  const int sessionId = repo::activeSupportSessionId(conn, userId, false);
  if (sessionId == 0) {
    out["conversation"] = nullptr;
    out["messages"] = json::array();
    return out;
  }
  const json row = *repo::supportSession(conn, sessionId, false);
  out["conversation"] = conversationJson(row, false, repo::supportQueuePosition(conn, sessionId));
  out["messages"] = messagesJson(repo::supportMessagesAfter(conn, sessionId, 0, 200), row["agentName"].get<std::string>());
  return out;
}

json SupportService::messages(int sessionId, int actorId, const std::string& role, int afterId) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  const auto row = repo::supportSession(conn, sessionId, false);
  if (!row) throw ApiError(404, "CONVERSATION_NOT_FOUND", "Conversation not found");
  if (!support::canRead(role, actorId, viewOf(*row))) denied();
  if (support::isStaff(role)) repo::touchAgent(conn, actorId);
  json out;
  out["conversation"] = conversationJson(*row, support::isStaff(role), repo::supportQueuePosition(conn, sessionId));
  out["messages"] = messagesJson(repo::supportMessagesAfter(conn, sessionId, afterId < 0 ? 0 : afterId, 200), (*row)["agentName"].get<std::string>());
  return out;
}

json SupportService::post(int sessionId, int actorId, const std::string& role, const std::string& content) {
  const std::string key = "support:" + std::to_string(actorId);
  if (limiter_.blocked(key)) throw ApiError(429, "RATE_LIMITED", "You are sending messages too fast. Please wait a moment.", nullptr, limiter_.retryAfterSeconds(key));
  std::string error;
  const std::string text = support::cleanMessage(content, error);
  if (text.empty()) {
    validation::Validator v;
    v.add("content", error);
    ensureValid(v);
  }
  limiter_.record(key);
  return tx([&](nanodbc::connection& conn) {
    const auto row = repo::supportSession(conn, sessionId, true);
    if (!row) throw ApiError(404, "CONVERSATION_NOT_FOUND", "Conversation not found");
    const support::SessionView view = viewOf(*row);
    if (!support::canRead(role, actorId, view)) denied();
    if (view.status == "Closed") throw ApiError(409, "CONVERSATION_CLOSED", "This conversation is closed");
    if (!support::canPost(role, actorId, view)) denied();
    const bool agent = support::isStaff(role);
    const bool firstOfBurst = agent && repo::lastSupportMessageSender(conn, sessionId) != "agent";
    const int id = repo::addSupportMessage(conn, sessionId, agent ? "agent" : "user", text, "");
    if (firstOfBurst) NotificationService::emit(conn, view.userId, 0, "Support", "support.reply", {{"agent", (*row)["agentName"].get<std::string>()}});
    json out;
    out["message"] = messageJson(json{{"id", id}, {"sender", agent ? "agent" : "user"}, {"text", text}, {"createdAt", ""}}, (*row)["agentName"].get<std::string>());
    return out;
  });
}

json SupportService::claim(int sessionId, int agentId, const std::string& role) {
  return tx([&](nanodbc::connection& conn) {
    const auto row = repo::supportSession(conn, sessionId, true);  // locked: two agents cannot both win
    if (!row) throw ApiError(404, "CONVERSATION_NOT_FOUND", "Conversation not found");
    const support::SessionView view = viewOf(*row);
    if (!support::isStaff(role)) denied();
    if (view.status == "Closed") throw ApiError(409, "CONVERSATION_CLOSED", "This conversation is closed");
    if (!support::canClaim(role, view)) throw ApiError(409, "ALREADY_CLAIMED", "Another agent already took this conversation");
    if (!repo::claimSupportSession(conn, sessionId, agentId)) throw ApiError(409, "ALREADY_CLAIMED", "Another agent already took this conversation");
    const auto agent = repo::userById(conn, agentId);
    const std::string name = agent ? agent->fullName : std::string("Support");
    repo::addSupportMessage(conn, sessionId, "system", support::encodeSystem("joined", name), "");
    NotificationService::emit(conn, view.userId, 0, "Support", "support.joined", {{"agent", name}});
    const json fresh = *repo::supportSession(conn, sessionId, false);
    json out;
    out["conversation"] = conversationJson(fresh, true, 0);
    return out;
  });
}

json SupportService::close(int sessionId, int actorId, const std::string& role, int rating, const std::string& comment) {
  std::string cleanComment = validation::trim(comment);
  validation::Validator v;
  if (rating != 0 && !support::validRating(rating)) v.add("rating", "rating must be from 1 to 5");
  if (algo::text::decodeUtf8(cleanComment).size() > 500) v.add("comment", "The comment is too long (max 500 characters)");
  ensureValid(v);
  return tx([&](nanodbc::connection& conn) {
    const auto row = repo::supportSession(conn, sessionId, true);
    if (!row) throw ApiError(404, "CONVERSATION_NOT_FOUND", "Conversation not found");
    const support::SessionView view = viewOf(*row);
    if (!support::canRead(role, actorId, view)) denied();
    if (view.status == "Closed") throw ApiError(409, "CONVERSATION_CLOSED", "This conversation is already closed");
    if (!support::canClose(role, actorId, view)) denied();
    const bool byUser = !support::isStaff(role);
    repo::closeSupportSession(conn, sessionId, byUser ? rating : 0, byUser ? cleanComment : std::string());
    repo::addSupportMessage(conn, sessionId, "system", support::encodeSystem("closed", byUser ? "user" : "agent"), "");
    const json fresh = *repo::supportSession(conn, sessionId, false);
    json out;
    out["conversation"] = conversationJson(fresh, support::isStaff(role), 0);
    return out;
  });
}

json SupportService::setNotes(int sessionId, int agentId, const std::string& role, const std::string& notes) {
  std::string clean = validation::trim(notes);
  if (algo::text::decodeUtf8(clean).size() > 1000) {
    validation::Validator v;
    v.add("notes", "The notes are too long (max 1000 characters)");
    ensureValid(v);
  }
  return tx([&](nanodbc::connection& conn) {
    const auto row = repo::supportSession(conn, sessionId, true);
    if (!row) throw ApiError(404, "CONVERSATION_NOT_FOUND", "Conversation not found");
    const support::SessionView view = viewOf(*row);
    if (!support::isStaff(role) || !support::canRead(role, agentId, view)) denied();
    repo::setSupportNotes(conn, sessionId, clean);
    json out;
    out["notes"] = clean;
    return out;
  });
}

json SupportService::inbox(int agentId, const std::string& role, const std::string& scope) {
  if (!support::isStaff(role)) denied();
  if (scope != "waiting" && scope != "mine" && scope != "closed") {
    validation::Validator v;
    v.add("scope", "scope must be waiting, mine or closed");
    ensureValid(v);
  }
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  repo::touchAgent(conn, agentId);
  json items = json::array();
  for (const auto& r : repo::supportInbox(conn, scope, agentId, role == "Admin")) {
    json it = r;
    for (const char* key : {"createdAt", "escalatedAt", "closedAt", "lastMessageAt"}) it[key] = utc(r[key].get<std::string>());
    items.push_back(it);
  }
  json out;
  out["items"] = items;
  out["online"] = repo::isAgentOnline(conn, agentId);
  out["waiting"] = repo::supportStatus(conn)["waiting"].get<int>();
  return out;
}

json SupportService::availability(int agentId) {
  auto lease = pool_.acquire();
  json out;
  out["online"] = repo::isAgentOnline(lease.conn(), agentId);
  return out;
}

json SupportService::setAvailability(int agentId, bool online) {
  auto lease = pool_.acquire();
  repo::setAgentOnline(lease.conn(), agentId, online);
  json out;
  out["online"] = online;
  return out;
}
