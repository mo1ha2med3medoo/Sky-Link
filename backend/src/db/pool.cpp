#include "db/pool.hpp"

#include <chrono>
#include <stdexcept>

namespace db {

ConnectionPool::ConnectionPool(std::string connectionString, std::size_t maxSize, int acquireTimeoutSeconds)
    : connStr_(std::move(connectionString)),
      maxSize_(maxSize == 0 ? 1 : maxSize),
      timeoutSeconds_(acquireTimeoutSeconds) {}

ConnectionPool::Lease ConnectionPool::acquire() {
  std::unique_lock<std::mutex> lock(m_);
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSeconds_);
  for (;;) {
    while (!idle_.empty()) {
      nanodbc::connection c = std::move(idle_.front());
      idle_.pop_front();
      if (c.connected()) return Lease(this, std::move(c));
      --created_;  // dead connection: forget it and look at the next one
    }
    if (created_ < maxSize_) {
      ++created_;
      lock.unlock();
      try {
        return Lease(this, nanodbc::connection(connStr_, 10));
      } catch (...) {
        lock.lock();
        --created_;
        cv_.notify_one();
        throw;
      }
    }
    if (cv_.wait_until(lock, deadline) == std::cv_status::timeout && idle_.empty() && created_ >= maxSize_)
      throw std::runtime_error("database connection pool exhausted");
  }
}

void ConnectionPool::release(nanodbc::connection&& conn, bool broken) {
  {
    std::lock_guard<std::mutex> lock(m_);
    if (broken || !conn.connected()) {
      --created_;
    } else {
      idle_.push_back(std::move(conn));
    }
  }
  cv_.notify_one();
}

}  // namespace db
