#pragma once
#include <condition_variable>
#include <mutex>
#include <thread>

#include "db/pool.hpp"

// Background job: every few minutes it looks for appointments that start within the next 24 hours and
// creates one reminder notification (and simulated e-mail) per booking and slot.
class ReminderJob {
 public:
  explicit ReminderJob(db::ConnectionPool& pool) : pool_(pool) {}
  ~ReminderJob() { stop(); }
  ReminderJob(const ReminderJob&) = delete;
  ReminderJob& operator=(const ReminderJob&) = delete;

  void start(int intervalSeconds, int windowHours);
  void stop();

  // One pass; returns how many reminders were created. `windowHours` can be widened for demos.
  int runOnce(int windowHours);

 private:
  db::ConnectionPool& pool_;
  std::thread worker_;
  std::mutex m_;
  std::condition_variable cv_;
  bool stopping_ = false;
};
