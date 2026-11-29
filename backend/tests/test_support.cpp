#include <string>

#include <gtest/gtest.h>

#include "ai/policy.hpp"
#include "services/notification_text.hpp"
#include "services/support_rules.hpp"

using namespace support;

namespace {
SessionView waiting() { return {1, 10, 0, "Escalated"}; }
SessionView active() { return {1, 10, 20, "HumanActive"}; }
SessionView closed() { return {1, 10, 20, "Closed"}; }
}  // namespace

TEST(SupportRules, WhoCanRead) {
  EXPECT_TRUE(canRead("User", 10, waiting()));
  EXPECT_FALSE(canRead("User", 11, waiting()));           // somebody else's chat
  EXPECT_TRUE(canRead("Agent", 20, waiting()));           // any agent can look at a waiting chat
  EXPECT_TRUE(canRead("Agent", 21, waiting()));
  EXPECT_TRUE(canRead("Agent", 20, active()));
  EXPECT_FALSE(canRead("Agent", 21, active()));           // but not a chat another agent took
  EXPECT_TRUE(canRead("Agent", 20, closed()));
  EXPECT_FALSE(canRead("Agent", 21, closed()));
  EXPECT_TRUE(canRead("Admin", 99, active()));
}

TEST(SupportRules, WhoCanPost) {
  EXPECT_TRUE(canPost("User", 10, waiting()));            // the applicant may add details while waiting
  EXPECT_TRUE(canPost("User", 10, active()));
  EXPECT_FALSE(canPost("User", 11, active()));
  EXPECT_FALSE(canPost("User", 10, closed()));
  EXPECT_FALSE(canPost("Agent", 20, waiting()));          // an agent must claim first
  EXPECT_TRUE(canPost("Agent", 20, active()));
  EXPECT_FALSE(canPost("Agent", 21, active()));
  EXPECT_FALSE(canPost("Agent", 20, closed()));
  EXPECT_FALSE(canPost("Admin", 99, active()));           // an admin who did not claim it cannot write in it
  EXPECT_FALSE(canPost("Visitor", 10, active()));
}

TEST(SupportRules, ClaimAndClose) {
  EXPECT_TRUE(canClaim("Agent", waiting()));
  EXPECT_TRUE(canClaim("Admin", waiting()));
  EXPECT_FALSE(canClaim("User", waiting()));
  EXPECT_FALSE(canClaim("Agent", active()));              // already taken
  EXPECT_FALSE(canClaim("Agent", closed()));
  EXPECT_TRUE(canClose("User", 10, waiting()));
  EXPECT_TRUE(canClose("User", 10, active()));
  EXPECT_FALSE(canClose("User", 11, active()));
  EXPECT_TRUE(canClose("Agent", 20, active()));
  EXPECT_FALSE(canClose("Agent", 21, active()));
  EXPECT_TRUE(canClose("Admin", 99, active()));
  EXPECT_FALSE(canClose("User", 10, closed()));
}

TEST(SupportRules, CleanMessage) {
  std::string e;
  EXPECT_EQ(cleanMessage("  hello\r\n\r\n\r\n\r\nworld \x01", e), "hello\n\nworld");
  EXPECT_TRUE(e.empty());
  EXPECT_EQ(cleanMessage("مرحبا", e), "مرحبا");
  EXPECT_EQ(cleanMessage("   \n ", e), "");
  EXPECT_FALSE(e.empty());
  e.clear();
  EXPECT_EQ(cleanMessage(std::string(1000, 'x'), e).size(), static_cast<std::size_t>(1000));
  EXPECT_TRUE(e.empty());
  EXPECT_EQ(cleanMessage(std::string(1001, 'x'), e), "");
  EXPECT_NE(e.find("too long"), std::string::npos);
  e.clear();
  std::string arabic;
  for (int i = 0; i < 1000; ++i) arabic += "ب";
  EXPECT_EQ(cleanMessage(arabic, e), arabic);  // 1000 characters, 2000 bytes: counted by characters
}

TEST(SupportRules, PreviewAndSystemEvents) {
  EXPECT_EQ(preview("  hello \n  world  "), "hello world");
  EXPECT_EQ(preview(std::string(100, 'a'), 10), std::string(10, 'a') + "…");
  EXPECT_EQ(preview("مرحبا بك في الدعم", 5), "مرحبا…");
  EXPECT_EQ(encodeSystem("joined", "Mona Adel"), "joined|Mona Adel");
  EXPECT_EQ(encodeSystem("closed"), "closed");
  EXPECT_EQ(decodeSystem("joined|Mona Adel"), std::make_pair(std::string("joined"), std::string("Mona Adel")));
  EXPECT_EQ(decodeSystem("closed"), std::make_pair(std::string("closed"), std::string()));
  EXPECT_TRUE(validRating(1) && validRating(5));
  EXPECT_FALSE(validRating(0) || validRating(6));
}

TEST(SupportRules, WantsHuman) {
  for (const char* yes : {"I want to talk to a human", "can I speak to a real person?", "connect me to an agent", "customer service please", "talk to someone",
                          "I need a support agent", "عايز اكلم موظف", "ممكن اتكلم مع شخص حقيقي", "عايز خدمة العملاء", "حد يكلمني", "محتاج دعم فني"})
    EXPECT_TRUE(ai::wantsHuman(yes)) << yes;
  for (const char* no : {"how do I book an appointment", "what is the fee for turkey", "how much is a tourist visa", "I am a person who wants a visa",
                         "the document agent said nothing", "ازاي احجز موعد", "كام رسوم تأشيرة تركيا", "my payment failed", ""})
    EXPECT_FALSE(ai::wantsHuman(no)) << no;
}

TEST(SupportRules, EmailTextsForSupportEvents) {
  const notify::Params p = {{"agent", "Mona Adel"}};
  const auto en = notify::renderEmail("support.joined", p, "en");
  EXPECT_NE(en.subject.find("support agent"), std::string::npos);
  EXPECT_NE(en.body.find("Mona Adel"), std::string::npos);
  EXPECT_NE(notify::renderEmail("support.reply", p, "ar").body.find("Mona Adel"), std::string::npos);
  EXPECT_NE(notify::renderEmail("support.reply", p, "en").subject.find("reply"), std::string::npos);
}
