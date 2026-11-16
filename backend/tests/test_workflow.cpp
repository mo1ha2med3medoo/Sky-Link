#include <set>
#include <string>

#include <gtest/gtest.h>

#include "services/notification_text.hpp"
#include "services/payment_gateway.hpp"
#include "services/status_rules.hpp"

// ---------------------------------------------------------------- status workflow
TEST(StatusRules, HappyPathIsAllowedStepByStep) {
  const char* path[] = {"Submitted", "PaymentPending", "Paid", "DocumentsUnderReview", "AppointmentConfirmed", "Approved"};
  for (int i = 0; i + 1 < 6; ++i) EXPECT_TRUE(status::canTransition(path[i], path[i + 1])) << path[i] << " -> " << path[i + 1];
}

TEST(StatusRules, ExtraDocumentsLoop) {
  EXPECT_TRUE(status::canTransition("DocumentsUnderReview", "AdditionalDocumentsRequired"));
  EXPECT_TRUE(status::canTransition("AdditionalDocumentsRequired", "DocumentsUnderReview"));
  EXPECT_TRUE(status::canTransition("AdditionalDocumentsRequired", "Rejected"));
}

TEST(StatusRules, CannotSkipAhead) {
  EXPECT_FALSE(status::canTransition("Submitted", "Paid"));
  EXPECT_FALSE(status::canTransition("PaymentPending", "Approved"));
  EXPECT_FALSE(status::canTransition("Paid", "AppointmentConfirmed"));
  EXPECT_FALSE(status::canTransition("DocumentsUnderReview", "Approved"));
}

TEST(StatusRules, CannotGoBackwards) {
  EXPECT_FALSE(status::canTransition("Paid", "PaymentPending"));
  EXPECT_FALSE(status::canTransition("AppointmentConfirmed", "DocumentsUnderReview"));
  EXPECT_FALSE(status::canTransition("PaymentPending", "Submitted"));
}

TEST(StatusRules, FinalStatesNeverChange) {
  for (const char* s : {"Approved", "Rejected", "Cancelled"}) {
    EXPECT_TRUE(status::isFinal(s)) << s;
    EXPECT_TRUE(status::next(s).empty()) << s;
    for (const auto& to : status::all()) EXPECT_FALSE(status::canTransition(s, to)) << s << " -> " << to;
  }
  EXPECT_FALSE(status::isFinal("Paid"));
}

TEST(StatusRules, NoStatusMovesToItselfAndEveryTargetIsKnown) {
  for (const auto& from : status::all()) {
    for (const auto& to : status::next(from)) {
      EXPECT_NE(from, to);
      EXPECT_TRUE(status::isKnown(to));
    }
  }
}

TEST(StatusRules, UnknownStatusesAreRejected) {
  EXPECT_FALSE(status::isKnown("Pending"));
  EXPECT_FALSE(status::isKnown(""));
  EXPECT_FALSE(status::canTransition("Nope", "Paid"));
  EXPECT_FALSE(status::canTransition("Paid", "Nope"));
  EXPECT_TRUE(status::next("Nope").empty());
  EXPECT_FALSE(status::isFinal("Nope"));
}

TEST(StatusRules, CancellableAndReschedulableMatchWhatTheApiPromised) {
  const std::set<std::string> cancellable = {"Submitted", "PaymentPending", "Paid", "DocumentsUnderReview", "AdditionalDocumentsRequired", "AppointmentConfirmed"};
  const std::set<std::string> reschedulable = {"PaymentPending", "Paid", "DocumentsUnderReview", "AdditionalDocumentsRequired", "AppointmentConfirmed"};
  for (const auto& s : status::all()) {
    EXPECT_EQ(status::isCancellable(s), cancellable.count(s) == 1) << s;
    EXPECT_EQ(status::isReschedulable(s), reschedulable.count(s) == 1) << s;
  }
}

// ---------------------------------------------------------------- payment gateway
TEST(Gateway, NormalizesCardNumbers) {
  EXPECT_EQ(gateway::normalizeCardNumber("4242 4242-4242 4242"), "4242424242424242");
  EXPECT_EQ(gateway::normalizeCardNumber("4242x4242"), "");
  EXPECT_EQ(gateway::normalizeCardNumber(""), "");
}

TEST(Gateway, LuhnCheck) {
  for (const char* ok : {"4242424242424242", "4000000000000002", "4000000000009995", "4000000000000069", "4000000000000127", "5555555555554444", "378282246310005"})
    EXPECT_TRUE(gateway::luhnValid(ok)) << ok;
  for (const char* bad : {"4242424242424241", "1234567890123456", "424242424242", "42424242424242424242", ""})
    EXPECT_FALSE(gateway::luhnValid(bad)) << bad;
}

TEST(Gateway, ParsesExpiry) {
  auto e = gateway::parseExpiry("07/29");
  ASSERT_TRUE(e.has_value());
  EXPECT_EQ(e->month, 7);
  EXPECT_EQ(e->year, 2029);
  EXPECT_EQ(gateway::parseExpiry("12/2031")->year, 2031);
  for (const char* bad : {"", "7/29", "13/29", "00/29", "07-29", "07/2", "ab/cd", "07/299"}) EXPECT_FALSE(gateway::parseExpiry(bad).has_value()) << bad;
}

TEST(Gateway, ValidatesCvc) {
  EXPECT_TRUE(gateway::isCvc("123"));
  EXPECT_TRUE(gateway::isCvc("1234"));
  for (const char* bad : {"", "12", "12345", "12a"}) EXPECT_FALSE(gateway::isCvc(bad)) << bad;
}

TEST(Gateway, ApprovesOrdinaryCardsAndDeclinesTestCards) {
  const gateway::Expiry good{12, 2030};
  EXPECT_TRUE(gateway::charge("4242424242424242", good, "123", 2026, 11).approved);
  EXPECT_TRUE(gateway::charge("5555555555554444", good, "123", 2026, 11).approved);
  EXPECT_EQ(gateway::charge("4000000000000002", good, "123", 2026, 11).reason, "CARD_DECLINED");
  EXPECT_EQ(gateway::charge("4000000000009995", good, "123", 2026, 11).reason, "INSUFFICIENT_FUNDS");
  EXPECT_EQ(gateway::charge("4000000000000069", good, "123", 2026, 11).reason, "CARD_EXPIRED");
  EXPECT_EQ(gateway::charge("4000000000000127", good, "123", 2026, 11).reason, "INCORRECT_CVC");
  EXPECT_FALSE(gateway::charge("4000000000000002", good, "123", 2026, 11).approved);
}

TEST(Gateway, ExpiryBoundary) {
  EXPECT_TRUE(gateway::charge("4242424242424242", {11, 2026}, "123", 2026, 11).approved);   // valid through the end of the month
  EXPECT_EQ(gateway::charge("4242424242424242", {10, 2026}, "123", 2026, 11).reason, "CARD_EXPIRED");
  EXPECT_EQ(gateway::charge("4242424242424242", {12, 2025}, "123", 2026, 1).reason, "CARD_EXPIRED");
  EXPECT_TRUE(gateway::charge("4242424242424242", {1, 2027}, "123", 2026, 12).approved);
}

// ---------------------------------------------------------------- e-mail text
TEST(EmailText, StatusChangeInBothLanguages) {
  notify::Params p = {{"reference", "VB-ABCD2345"}, {"status", "Paid"}};
  auto en = notify::renderEmail("status.Paid", p, "en");
  EXPECT_NE(en.subject.find("VB-ABCD2345"), std::string::npos);
  EXPECT_NE(en.subject.find("Paid"), std::string::npos);
  EXPECT_NE(en.body.find("simulated"), std::string::npos);
  auto ar = notify::renderEmail("status.Paid", p, "ar");
  EXPECT_NE(ar.subject.find("تم الدفع"), std::string::npos);
  EXPECT_NE(ar.body.find("VB-ABCD2345"), std::string::npos);
}

TEST(EmailText, NoteIsIncludedWhenPresent) {
  notify::Params p = {{"reference", "VB-1"}, {"note", "Please upload a clearer bank statement"}};
  EXPECT_NE(notify::renderEmail("status.AdditionalDocumentsRequired", p, "en").body.find("clearer bank statement"), std::string::npos);
  p.erase("note");
  EXPECT_EQ(notify::renderEmail("status.AdditionalDocumentsRequired", p, "en").body.find("Note:"), std::string::npos);
}

TEST(EmailText, PaymentAndReminderEvents) {
  notify::Params p = {{"reference", "VB-1"}, {"amount", "42.00"}, {"currency", "USD"}, {"last4", "4242"}, {"providerRef", "SIM-AAAA"},
                      {"reason", "INSUFFICIENT_FUNDS"}, {"date", "2026-11-05"}, {"time", "09:00"}};
  auto ok = notify::renderEmail("payment.success", p, "en");
  EXPECT_NE(ok.body.find("4242"), std::string::npos);
  EXPECT_NE(ok.body.find("SIM-AAAA"), std::string::npos);
  EXPECT_EQ(ok.body.find("4242424242424242"), std::string::npos);  // never a full card number
  EXPECT_NE(notify::renderEmail("payment.failed", p, "en").body.find("insufficient funds"), std::string::npos);
  EXPECT_NE(notify::renderEmail("payment.failed", p, "ar").body.find("الرصيد غير كافٍ"), std::string::npos);
  auto rem = notify::renderEmail("reminder.appointment", p, "en");
  EXPECT_NE(rem.body.find("2026-11-05"), std::string::npos);
  EXPECT_NE(rem.body.find("09:00"), std::string::npos);
}

TEST(EmailText, UnknownEventStillProducesSomething) {
  auto t = notify::renderEmail("something.new", {{"reference", "VB-9"}}, "en");
  EXPECT_EQ(t.subject, "something.new");
  EXPECT_NE(t.body.find("VB-9"), std::string::npos);
}
