// Integration tests of the human-support chat against the real database (run database/reset-demo.ps1 first).
// Everything a test creates is removed. Skipped when the database is not reachable.
#include <atomic>
#include <functional>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "core/api_error.hpp"
#include "db_fixture.hpp"
#include "services/support_service.hpp"

using nlohmann::json;

namespace {

std::string codeOf(const std::function<void()>& call) {
  try {
    call();
    return "none";
  } catch (const ApiError& e) {
    return e.code();
  }
}

struct Defer {
  std::function<void()> fn;
  ~Defer() {
    try {
      fn();
    } catch (...) {
    }
  }
};

// A conversation left open by an earlier manual try would be returned instead of a new one.
void closeActive(dbtest::Fixture& fx) {
  fx.exec("UPDATE dbo.ChatSessions SET Status = 'Closed', ClosedAt = SYSUTCDATETIME() WHERE UserId IN (" + std::to_string(fx.userA) + ", " + std::to_string(fx.userB) +
          ") AND Status IN ('Escalated', 'HumanActive')");
}

int supportNotifications(dbtest::Fixture& fx, int userId, const std::string& event) {
  return fx.scalar("SELECT COUNT(*) FROM dbo.Notifications WHERE UserId = " + std::to_string(userId) + " AND NotificationType = 'Support' AND Title = N'" + event +
                   "' AND CreatedAt >= CAST('" + fx.startedAt + "' AS DATETIME2)");
}

bool inList(const json& inbox, int id) {
  for (const auto& it : inbox["items"])
    if (it["id"].get<int>() == id) return true;
  return false;
}

int lastId(const json& messages) {
  int last = 0;
  for (const auto& m : messages["messages"]) last = m["id"].get<int>();
  return last;
}

#define INIT_OR_SKIP(fx)                                                \
  std::string skipReason;                                               \
  if (!(fx).init(skipReason)) GTEST_SKIP() << "database not available: " << skipReason; \
  closeActive(fx);                                                      \
  ASSERT_TRUE((fx).agentId > 0 && (fx).agent2Id > 0)

}  // namespace

TEST(SupportFlow, OpeningCopiesTheChatHistoryAndIsIdempotent) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const std::vector<ai::ChatMessage> transcript = {{"user", "How much is a visa for Turkey?"}, {"assistant", "It is 60 USD."}, {"user", "I want to talk to a person"}};
  const json r = svc.open(fx.userA, "en", transcript, "", 0);
  EXPECT_TRUE(r["created"].get<bool>());
  const int id = r["conversation"]["id"].get<int>();
  EXPECT_EQ(r["conversation"]["status"].get<std::string>(), "Escalated");
  EXPECT_TRUE(r["conversation"]["queuePosition"].get<int>() >= 1);
  EXPECT_EQ(r["conversation"]["subject"].get<std::string>(), "How much is a visa for Turkey?");
  ASSERT_EQ(r["messages"].size(), static_cast<std::size_t>(3));
  EXPECT_EQ(r["messages"].at(0)["sender"].get<std::string>(), "user");
  EXPECT_EQ(r["messages"].at(1)["sender"].get<std::string>(), "bot");
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.SupportTickets WHERE SessionId = " + std::to_string(id) + " AND Status = 'Open'"), 1);

  const json again = svc.open(fx.userA, "en", {}, "One more detail", 0);  // the same open conversation, not a second one
  EXPECT_FALSE(again["created"].get<bool>());
  EXPECT_EQ(again["conversation"]["id"].get<int>(), id);
  EXPECT_EQ(again["messages"].size(), static_cast<std::size_t>(4));
  EXPECT_EQ(svc.current(fx.userA)["conversation"]["id"].get<int>(), id);
  EXPECT_TRUE(svc.current(fx.userB)["conversation"].is_null());
}

TEST(SupportFlow, OnlyTheRightPeopleCanReadAndWrite) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userA, "en", {}, "I need help with my booking", 0)["conversation"]["id"].get<int>();
  EXPECT_EQ(codeOf([&] { svc.messages(id, fx.userB, "User", 0); }), "FORBIDDEN");   // somebody else's chat
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.userB, "User", "hi"); }), "FORBIDDEN");
  EXPECT_EQ(codeOf([&] { svc.messages(id, fx.agentId, "Agent", 0); }), "none");      // a waiting chat can be read by any agent
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.agentId, "Agent", "hello"); }), "FORBIDDEN");  // but not answered before claiming it
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.userA, "User", "more details"); }), "none");
  EXPECT_EQ(codeOf([&] { svc.inbox(fx.userA, "User", "waiting"); }), "FORBIDDEN");
  EXPECT_EQ(codeOf([&] { svc.claim(id, fx.userA, "User"); }), "FORBIDDEN");
  EXPECT_TRUE(inList(svc.inbox(fx.agentId, "Agent", "waiting"), id));
  EXPECT_EQ(codeOf([&] { svc.messages(999999, fx.agentId, "Agent", 0); }), "CONVERSATION_NOT_FOUND");
}

TEST(SupportFlow, ClaimingAssignsTheAgentAndNotifiesTheApplicant) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userA, "en", {}, "Please help", 0)["conversation"]["id"].get<int>();
  const json claimed = svc.claim(id, fx.agentId, "Agent");
  EXPECT_EQ(claimed["conversation"]["status"].get<std::string>(), "HumanActive");
  const std::string agentName = claimed["conversation"]["agentName"].get<std::string>();
  EXPECT_FALSE(agentName.empty());

  const json seen = svc.messages(id, fx.userA, "User", 0);
  bool joined = false;
  for (const auto& m : seen["messages"]) joined = joined || (m["sender"].get<std::string>() == "system" && m["event"].get<std::string>() == "joined" && m["arg"].get<std::string>() == agentName);
  EXPECT_TRUE(joined);
  EXPECT_EQ(supportNotifications(fx, fx.userA, "support.joined"), 1);

  EXPECT_EQ(codeOf([&] { svc.claim(id, fx.agent2Id, "Agent"); }), "ALREADY_CLAIMED");
  EXPECT_EQ(codeOf([&] { svc.messages(id, fx.agent2Id, "Agent", 0); }), "FORBIDDEN");  // another agent's chat
  EXPECT_EQ(codeOf([&] { svc.messages(id, fx.adminId, "Admin", 0); }), "none");        // admins see everything
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.adminId, "Admin", "hi"); }), "FORBIDDEN");    // but only the assigned agent writes
}

TEST(SupportFlow, TwoAgentsClaimingAtTheSameTimeOnlyOneWins) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userB, "en", {}, "Race", 0)["conversation"]["id"].get<int>();
  std::atomic<bool> go{false};
  std::atomic<int> won{0}, lost{0}, other{0};
  auto worker = [&](int agent) {
    while (!go.load()) std::this_thread::yield();
    try {
      svc.claim(id, agent, "Agent");
      ++won;
    } catch (const ApiError& e) {
      if (e.code() == "ALREADY_CLAIMED") ++lost;
      else ++other;
    } catch (...) {
      ++other;
    }
  };
  std::thread a(worker, fx.agentId), b(worker, fx.agent2Id);
  go = true;
  a.join();
  b.join();
  EXPECT_EQ(won.load(), 1);
  EXPECT_EQ(lost.load(), 1);
  EXPECT_EQ(other.load(), 0);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.ChatMessages WHERE SessionId = " + std::to_string(id) + " AND Sender = 'system'"), 1);  // one "joined" line
}

TEST(SupportFlow, RepliesArePolledAndOnlyTheFirstOfABurstNotifies) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userA, "en", {}, "Hello?", 0)["conversation"]["id"].get<int>();
  svc.claim(id, fx.agentId, "Agent");
  const int seenByUser = lastId(svc.messages(id, fx.userA, "User", 0));

  svc.post(id, fx.agentId, "Agent", "Hi, how can I help?");
  svc.post(id, fx.agentId, "Agent", "I can see your booking.");
  const json poll = svc.messages(id, fx.userA, "User", seenByUser);  // only what is new
  ASSERT_EQ(poll["messages"].size(), static_cast<std::size_t>(2));
  EXPECT_EQ(poll["messages"].at(0)["sender"].get<std::string>(), "agent");
  EXPECT_EQ(poll["messages"].at(0)["text"].get<std::string>(), "Hi, how can I help?");
  EXPECT_FALSE(poll["messages"].at(0)["agentName"].get<std::string>().empty());
  EXPECT_EQ(supportNotifications(fx, fx.userA, "support.reply"), 1);  // two messages in a row: one notification

  svc.post(id, fx.userA, "User", "My payment failed");
  const json agentPoll = svc.messages(id, fx.agentId, "Agent", lastId(poll));
  ASSERT_EQ(agentPoll["messages"].size(), static_cast<std::size_t>(1));
  EXPECT_EQ(agentPoll["messages"].at(0)["sender"].get<std::string>(), "user");
  svc.post(id, fx.agentId, "Agent", "Let me check.");
  EXPECT_EQ(supportNotifications(fx, fx.userA, "support.reply"), 2);  // a new burst after the applicant wrote
  EXPECT_TRUE(agentPoll["conversation"]["userName"].is_string());       // staff see who it is
}

TEST(SupportFlow, BadMessagesClosingAndRatings) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userA, "en", {}, "Help", 0)["conversation"]["id"].get<int>();
  svc.claim(id, fx.agentId, "Agent");
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.userA, "User", "   "); }), "VALIDATION_ERROR");
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.userA, "User", std::string(1001, 'x')); }), "VALIDATION_ERROR");
  EXPECT_EQ(codeOf([&] { svc.close(id, fx.userA, "User", 9, ""); }), "VALIDATION_ERROR");
  EXPECT_EQ(codeOf([&] { svc.close(id, fx.userB, "User", 0, ""); }), "FORBIDDEN");
  EXPECT_EQ(codeOf([&] { svc.close(id, fx.agent2Id, "Agent", 0, ""); }), "FORBIDDEN");  // not their chat

  const json closed = svc.close(id, fx.userA, "User", 5, "Very helpful");
  EXPECT_EQ(closed["conversation"]["status"].get<std::string>(), "Closed");
  EXPECT_EQ(closed["conversation"]["rating"].get<int>(), 5);
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.SupportTickets WHERE SessionId = " + std::to_string(id) + " AND Status = 'Resolved' AND Rating = 5"), 1);
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.userA, "User", "one more thing"); }), "CONVERSATION_CLOSED");
  EXPECT_EQ(codeOf([&] { svc.close(id, fx.userA, "User", 0, ""); }), "CONVERSATION_CLOSED");
  EXPECT_TRUE(inList(svc.inbox(fx.agentId, "Agent", "closed"), id));
  EXPECT_FALSE(inList(svc.inbox(fx.agentId, "Agent", "mine"), id));

  const json fresh = svc.open(fx.userA, "en", {}, "A new question", 0);  // after closing, a new conversation can start
  EXPECT_TRUE(fresh["created"].get<bool>());
  EXPECT_NE(fresh["conversation"]["id"].get<int>(), id);
}

TEST(SupportFlow, ClosingByTheAgentAndTheInboxScopes) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userB, "ar", {}, "محتاج مساعدة", 0)["conversation"]["id"].get<int>();
  EXPECT_TRUE(inList(svc.inbox(fx.agentId, "Agent", "waiting"), id));
  svc.claim(id, fx.agentId, "Agent");
  EXPECT_FALSE(inList(svc.inbox(fx.agentId, "Agent", "waiting"), id));
  EXPECT_TRUE(inList(svc.inbox(fx.agentId, "Agent", "mine"), id));
  EXPECT_FALSE(inList(svc.inbox(fx.agent2Id, "Agent", "mine"), id));
  EXPECT_TRUE(inList(svc.inbox(fx.adminId, "Admin", "mine"), id));
  EXPECT_EQ(codeOf([&] { svc.inbox(fx.agentId, "Agent", "everything"); }), "VALIDATION_ERROR");

  svc.post(id, fx.agentId, "Agent", "تم حل المشكلة");
  const json closed = svc.close(id, fx.agentId, "Agent", 0, "");
  EXPECT_EQ(closed["conversation"]["status"].get<std::string>(), "Closed");
  const json mineAfter = svc.inbox(fx.agentId, "Agent", "closed");
  EXPECT_TRUE(inList(mineAfter, id));
  for (const auto& it : mineAfter["items"])
    if (it["id"].get<int>() == id) {
      EXPECT_EQ(it["lastMessage"].get<std::string>().empty(), false);
      EXPECT_EQ(it["subject"].get<std::string>(), "محتاج مساعدة");  // Arabic survives the round trip
    }
}

TEST(SupportFlow, InternalNotesAreForTheTeamOnly) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int id = svc.open(fx.userA, "en", {}, "Help", 0)["conversation"]["id"].get<int>();
  svc.claim(id, fx.agentId, "Agent");
  EXPECT_EQ(svc.setNotes(id, fx.agentId, "Agent", "Applicant is frustrated, offer a call")["notes"].get<std::string>(), "Applicant is frustrated, offer a call");
  EXPECT_EQ(svc.messages(id, fx.agentId, "Agent", 0)["conversation"]["notes"].get<std::string>(), "Applicant is frustrated, offer a call");
  EXPECT_FALSE(svc.messages(id, fx.userA, "User", 0)["conversation"].contains("notes"));  // never shown to the applicant
  EXPECT_EQ(codeOf([&] { svc.setNotes(id, fx.agent2Id, "Agent", "x"); }), "FORBIDDEN");
  EXPECT_EQ(codeOf([&] { svc.setNotes(id, fx.userA, "User", "x"); }), "FORBIDDEN");
  EXPECT_EQ(codeOf([&] { svc.setNotes(id, fx.agentId, "Agent", std::string(1001, 'n')); }), "VALIDATION_ERROR");
}

TEST(SupportFlow, AvailabilityAndStatus) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const bool wasOnline = svc.availability(fx.agent2Id)["online"].get<bool>();
  Defer restore{[&] { svc.setAvailability(fx.agent2Id, wasOnline); }};
  svc.setAvailability(fx.agent2Id, false);
  const int before = svc.status()["agentsOnline"].get<int>();
  EXPECT_FALSE(svc.availability(fx.agent2Id)["online"].get<bool>());
  svc.setAvailability(fx.agent2Id, true);
  EXPECT_EQ(svc.status()["agentsOnline"].get<int>(), before + 1);
  EXPECT_TRUE(svc.availability(fx.agent2Id)["online"].get<bool>());
  svc.setAvailability(fx.agent2Id, false);
  EXPECT_EQ(svc.status()["agentsOnline"].get<int>(), before);
  const int waiting = svc.status()["waiting"].get<int>();
  svc.open(fx.userA, "en", {}, "Queue", 0);
  EXPECT_EQ(svc.status()["waiting"].get<int>(), waiting + 1);
}

TEST(SupportFlow, MessagesAreRateLimited) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool, 3);  // 3 messages per minute
  const int id = svc.open(fx.userA, "en", {}, "Spam test", 0)["conversation"]["id"].get<int>();
  for (int i = 0; i < 3; ++i) svc.post(id, fx.userA, "User", "message " + std::to_string(i));
  EXPECT_EQ(codeOf([&] { svc.post(id, fx.userA, "User", "one too many"); }), "RATE_LIMITED");
}

TEST(SupportFlow, ALinkedBookingMustBelongToTheApplicant) {
  dbtest::Fixture fx;
  INIT_OR_SKIP(fx);
  SupportService svc(*fx.pool);
  const int mine = fx.scalar("SELECT TOP 1 BookingId FROM dbo.Bookings WHERE UserId = " + std::to_string(fx.userA) + " ORDER BY BookingId");
  const int theirs = fx.scalar("SELECT TOP 1 BookingId FROM dbo.Bookings WHERE UserId <> " + std::to_string(fx.userA) + " ORDER BY BookingId");
  ASSERT_TRUE(mine > 0 && theirs > 0);
  EXPECT_EQ(codeOf([&] { svc.open(fx.userA, "en", {}, "About a booking", theirs); }), "BOOKING_NOT_FOUND");
  const json r = svc.open(fx.userA, "en", {}, "About a booking", mine);
  EXPECT_FALSE(r["conversation"]["bookingReference"].get<std::string>().empty());
}
