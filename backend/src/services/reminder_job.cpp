#include "services/reminder_job.hpp"

#include <chrono>

#include "core/logger.hpp"
#include "repositories/repositories.hpp"
#include "services/notification_service.hpp"

int ReminderJob::runOnce(int windowHours) {
  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  int created = 0;
  for (const ReminderRow& r : repo::dueReminders(conn, windowHours)) {
    try {
      nanodbc::transaction txn(conn);
      NotificationService::emit(conn, r.userId, r.bookingId, "Reminder", "reminder.appointment",
                                {{"reference", r.reference}, {"slotId", std::to_string(r.slotId)},
                                 {"date", r.date}, {"time", r.time.substr(0, 5)}});
      txn.commit();
      ++created;
    } catch (const std::exception& e) {
      logx::warn(std::string("reminder for booking ") + r.reference + " failed: " + e.what());
    }
  }
  return created;
}

void ReminderJob::start(int intervalSeconds, int windowHours) {
  if (worker_.joinable()) return;
  if (intervalSeconds < 5) intervalSeconds = 5;
  worker_ = std::thread([this, intervalSeconds, windowHours] {
    std::unique_lock<std::mutex> lock(m_);
    while (!stopping_) {
      lock.unlock();
      try {
        const int n = runOnce(windowHours);
        if (n > 0) logx::info("Reminders created: " + std::to_string(n));
      } catch (const std::exception& e) {
        logx::warn(std::string("Reminder job failed: ") + e.what());
      }
      lock.lock();
      cv_.wait_for(lock, std::chrono::seconds(intervalSeconds), [this] { return stopping_; });
    }
  });
}

void ReminderJob::stop() {
  {
    std::lock_guard<std::mutex> lock(m_);
    stopping_ = true;
  }
  cv_.notify_all();
  if (worker_.joinable()) worker_.join();
}
