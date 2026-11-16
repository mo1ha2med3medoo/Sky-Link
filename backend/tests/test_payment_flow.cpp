// Integration tests for payments, the status workflow, notifications and reminders against the real database.
// They are skipped when the database is not reachable (run database/reset-demo.ps1 first).
#include <atomic>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "core/api_error.hpp"
#include "db_fixture.hpp"
#include "repositories/repositories.hpp"
#include "services/booking_service.hpp"
#include "services/notification_service.hpp"
#include "services/payment_service.hpp"

using dbtest::Fixture;
using dbtest::makeInput;

namespace {

PayInput card(int bookingId, const char* number = "4242 4242 4242 4242") {
  PayInput p;
  p.bookingId = bookingId;
  p.cardNumber = number;
  p.cardHolder = "Test Holder";
  p.expiry = "12/35";
  p.cvc = "123";
  return p;
}

std::string statusOf(Fixture& fx, int bookingId) {
  return fx.scalarText("SELECT Status FROM dbo.Bookings WHERE BookingId = " + std::to_string(bookingId));
}

int notifications(Fixture& fx, int userId, int bookingId, const std::string& event) {
  return fx.scalar("SELECT COUNT(*) FROM dbo.Notifications WHERE UserId = " + std::to_string(userId) + " AND BookingId = " +
                   std::to_string(bookingId) + " AND Title = N'" + event + "'");
}

int payments(Fixture& fx, int bookingId, const std::string& status) {
  return fx.scalar("SELECT COUNT(*) FROM dbo.Payments WHERE BookingId = " + std::to_string(bookingId) + " AND Status = '" + status + "'");
}

int historyRows(Fixture& fx, int bookingId, const std::string& newStatus) {
  return fx.scalar("SELECT COUNT(*) FROM dbo.StatusHistory WHERE BookingId = " + std::to_string(bookingId) + " AND NewStatus = '" + newStatus + "'");
}

}  // namespace

TEST(PaymentFlow, SuccessfulPaymentMovesTheBookingToPaidAndNotifies) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(340, 2);

  const nlohmann::json created = bookings.create(fx.userA, makeInput(fx.visaId, slot));
  const int id = created["id"].get<int>();
  const std::string ref = created["reference"].get<std::string>();
  EXPECT_EQ(notifications(fx, fx.userA, id, "booking.created"), 1);

  const nlohmann::json res = pay.pay(fx.userA, card(id));
  EXPECT_TRUE(res["success"].get<bool>());
  EXPECT_EQ(res["payment"]["status"].get<std::string>(), "Success");
  EXPECT_EQ(res["payment"]["cardLast4"].get<std::string>(), "4242");
  EXPECT_EQ(res["booking"]["status"].get<std::string>(), "Paid");

  EXPECT_EQ(statusOf(fx, id), "Paid");
  EXPECT_EQ(historyRows(fx, id, "Paid"), 1);
  EXPECT_EQ(notifications(fx, fx.userA, id, "payment.success"), 1);
  // only the last four digits are stored
  EXPECT_EQ(fx.scalar("SELECT COUNT(*) FROM dbo.Payments WHERE BookingId = " + std::to_string(id) + " AND CardLast4 = '4242'"), 1);
  // the simulated e-mails (booking created + payment received) are in the outbox
  EXPECT_TRUE(fx.scalar("SELECT COUNT(*) FROM dbo.EmailOutbox WHERE Subject LIKE N'%" + ref + "%'") >= 2);
}

TEST(PaymentFlow, DeclinedCardKeepsPaymentPendingRecordsTheAttemptAndRetryWorks) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(341, 2);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();

  const nlohmann::json declined = pay.pay(fx.userA, card(id, "4000 0000 0000 0002"));
  EXPECT_FALSE(declined["success"].get<bool>());
  EXPECT_EQ(declined["payment"]["status"].get<std::string>(), "Failed");
  EXPECT_EQ(declined["payment"]["failureReason"].get<std::string>(), "CARD_DECLINED");
  EXPECT_EQ(declined["booking"]["status"].get<std::string>(), "PaymentPending");
  EXPECT_EQ(notifications(fx, fx.userA, id, "payment.failed"), 1);
  EXPECT_EQ(payments(fx, id, "Failed"), 1);

  const nlohmann::json funds = pay.pay(fx.userA, card(id, "4000 0000 0000 9995"));
  EXPECT_EQ(funds["payment"]["failureReason"].get<std::string>(), "INSUFFICIENT_FUNDS");

  const nlohmann::json retry = pay.pay(fx.userA, card(id));  // another card works
  EXPECT_TRUE(retry["success"].get<bool>());
  EXPECT_EQ(statusOf(fx, id), "Paid");
  EXPECT_EQ(payments(fx, id, "Failed"), 2);
  EXPECT_EQ(payments(fx, id, "Success"), 1);
}

TEST(PaymentFlow, ExpiredCardIsDeclined) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(342, 2);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  PayInput old = card(id);
  old.expiry = "01/20";
  const nlohmann::json res = pay.pay(fx.userA, old);
  EXPECT_FALSE(res["success"].get<bool>());
  EXPECT_EQ(res["payment"]["failureReason"].get<std::string>(), "CARD_EXPIRED");
}

TEST(PaymentFlow, CannotPayTwiceOrForSomeoneElsesBooking) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(343, 3);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  const int other = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();

  bool notMine = false;
  try {
    pay.pay(fx.userB, card(other));
  } catch (const ApiError& e) {
    notMine = e.status() == 404;
  }
  EXPECT_TRUE(notMine);
  EXPECT_EQ(payments(fx, other, "Success") + payments(fx, other, "Failed"), 0);

  pay.pay(fx.userA, card(id));
  bool again = false;
  try {
    pay.pay(fx.userA, card(id));
  } catch (const ApiError& e) {
    again = e.status() == 409 && e.code() == "ALREADY_PAID";
  }
  EXPECT_TRUE(again);
  EXPECT_EQ(payments(fx, id, "Success"), 1);
}

TEST(PaymentFlow, TwoSimultaneousPaymentsOnlyOneSucceeds) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(344, 2);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();

  std::atomic<bool> go{false};
  std::atomic<int> ok{0}, alreadyPaid{0}, other{0};
  auto worker = [&] {
    while (!go.load()) std::this_thread::yield();
    try {
      const nlohmann::json r = pay.pay(fx.userA, card(id));
      if (r["success"].get<bool>()) ++ok;
      else ++other;
    } catch (const ApiError& e) {
      if (e.code() == "ALREADY_PAID") ++alreadyPaid;
      else ++other;
    } catch (...) {
      ++other;
    }
  };
  std::thread a(worker), b(worker);
  go = true;
  a.join();
  b.join();
  EXPECT_EQ(ok.load(), 1);
  EXPECT_EQ(alreadyPaid.load(), 1);
  EXPECT_EQ(other.load(), 0);
  EXPECT_EQ(payments(fx, id, "Success"), 1);
}

TEST(PaymentFlow, BadCardInputIsRejectedWithoutEchoingTheCardNumber) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  nlohmann::json body = nlohmann::json::object();
  body["bookingId"] = 1;
  body["cardNumber"] = "1234567890123456";  // fails the Luhn check
  body["cardHolder"] = "A";
  body["expiry"] = "13/99";
  body["cvc"] = "1";
  bool rejected = false, leaked = false;
  try {
    pay.parse(body);
  } catch (const ApiError& e) {
    rejected = e.status() == 400 && e.code() == "VALIDATION_ERROR";
    leaked = std::string(e.what()).find("1234567890123456") != std::string::npos ||
             e.details().dump().find("1234567890123456") != std::string::npos;
  }
  EXPECT_TRUE(rejected);
  EXPECT_FALSE(leaked);
}

TEST(StatusWorkflow, AdminChangesFollowTheRulesAndNotifyTheApplicant) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(345, 2);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  pay.pay(fx.userA, card(id));

  auto change = [&](const std::string& to) -> std::string {
    try {
      bookings.changeStatus(id, to, "", fx.adminId);
      return "none";
    } catch (const ApiError& e) {
      return e.code();
    }
  };
  EXPECT_EQ(change("AppointmentConfirmed"), "INVALID_TRANSITION");  // documents must be reviewed first
  EXPECT_EQ(change("Approved"), "INVALID_TRANSITION");
  EXPECT_EQ(change("Paid"), "INVALID_TRANSITION");                  // no moving backwards or to itself
  EXPECT_EQ(change("Nonsense"), "VALIDATION_ERROR");
  EXPECT_EQ(statusOf(fx, id), "Paid");

  EXPECT_EQ(change("DocumentsUnderReview"), "none");
  EXPECT_EQ(change("AdditionalDocumentsRequired"), "none");
  EXPECT_EQ(change("DocumentsUnderReview"), "none");                // the extra-documents loop
  EXPECT_EQ(change("AppointmentConfirmed"), "none");
  EXPECT_EQ(change("Approved"), "none");
  EXPECT_EQ(change("Cancelled"), "INVALID_TRANSITION");             // Approved is final
  EXPECT_EQ(statusOf(fx, id), "Approved");

  EXPECT_EQ(notifications(fx, fx.userA, id, "status.DocumentsUnderReview"), 2);
  EXPECT_EQ(notifications(fx, fx.userA, id, "status.Approved"), 1);
  EXPECT_EQ(historyRows(fx, id, "Approved"), 1);
}

TEST(StatusWorkflow, CancellingNotifiesAndFreesTheSlot) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  const int slot = fx.makeSlot(346, 2);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  EXPECT_EQ(fx.bookedCount(slot), 1);
  bookings.cancel(id, fx.userA, "User");
  EXPECT_EQ(fx.bookedCount(slot), 0);
  EXPECT_EQ(statusOf(fx, id), "Cancelled");
  EXPECT_EQ(notifications(fx, fx.userA, id, "status.Cancelled"), 1);

  // an admin cancelling a paid booking also frees the slot
  PaymentService pay(*fx.pool, bookings);
  const int id2 = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  pay.pay(fx.userA, card(id2));
  EXPECT_EQ(fx.bookedCount(slot), 1);
  bookings.changeStatus(id2, "Cancelled", "Cancelled at the applicant's request", fx.adminId);
  EXPECT_EQ(fx.bookedCount(slot), 0);
}

TEST(NotificationsFlow, ListUnreadCountAndMarkRead) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  NotificationService notes(*fx.pool);
  const int slot = fx.makeSlot(347, 2);
  const int before = notes.unread(fx.userA);
  const int id = bookings.create(fx.userA, makeInput(fx.visaId, slot))["id"].get<int>();
  EXPECT_EQ(notes.unread(fx.userA), before + 1);

  const nlohmann::json list = notes.list(fx.userA, 50, true);
  EXPECT_EQ(list["unread"].get<int>(), before + 1);
  const int notificationId = fx.scalar("SELECT TOP 1 NotificationId FROM dbo.Notifications WHERE UserId = " + std::to_string(fx.userA) +
                                       " AND BookingId = " + std::to_string(id) + " ORDER BY NotificationId DESC");
  bool strangerBlocked = false;
  try {
    notes.markRead(notificationId, fx.userB);  // somebody else's notification
  } catch (const ApiError& e) {
    strangerBlocked = e.status() == 404;
  }
  EXPECT_TRUE(strangerBlocked);
  EXPECT_EQ(notes.unread(fx.userA), before + 1);

  notes.markRead(notificationId, fx.userA);
  EXPECT_EQ(notes.unread(fx.userA), before);
}

TEST(Reminders, AnUpcomingAppointmentGetsExactlyOneReminder) {
  Fixture fx;
  std::string reason;
  if (!fx.init(reason)) GTEST_SKIP() << "database not available: " << reason;
  BookingService bookings(*fx.pool);
  PaymentService pay(*fx.pool, bookings);
  const int slot = fx.makeSlot(1, 2, "08:30");  // tomorrow 08:30: always within the next 48 hours
  const nlohmann::json created = bookings.create(fx.userA, makeInput(fx.visaId, slot));
  const int id = created["id"].get<int>();
  const std::string ref = created["reference"].get<std::string>();

  auto dueFor = [&](int bookingId, ReminderRow* out) {
    auto lease = fx.pool->acquire();
    for (const ReminderRow& r : repo::dueReminders(lease.conn(), 48))
      if (r.bookingId == bookingId) {
        if (out) *out = r;
        return true;
      }
    return false;
  };
  EXPECT_FALSE(dueFor(id, nullptr));  // unpaid bookings get no reminder
  pay.pay(fx.userA, card(id));
  ReminderRow row;
  ASSERT_TRUE(dueFor(id, &row));
  EXPECT_EQ(row.slotId, slot);

  {  // create the reminder exactly like the background job does
    auto lease = fx.pool->acquire();
    NotificationService::emit(lease.conn(), row.userId, row.bookingId, "Reminder", "reminder.appointment",
                              {{"reference", ref}, {"slotId", std::to_string(row.slotId)}, {"date", row.date}, {"time", row.time.substr(0, 5)}});
  }
  EXPECT_FALSE(dueFor(id, nullptr));  // already reminded for this slot
  EXPECT_EQ(notifications(fx, fx.userA, id, "reminder.appointment"), 1);
}
