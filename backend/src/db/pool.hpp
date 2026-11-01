#pragma once
// Thread-safe pool of ODBC connections. acquire() returns a Lease; the connection goes back to the
// pool when the Lease is destroyed. Crow handles requests on several threads, so every request
// borrows its own connection.
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>

#include <nanodbc/nanodbc.h>

namespace db {

class ConnectionPool {
 public:
  class Lease {
   public:
    Lease(ConnectionPool* pool, nanodbc::connection conn) : pool_(pool), conn_(std::move(conn)) {}
    Lease(Lease&& o) noexcept : pool_(o.pool_), conn_(std::move(o.conn_)), broken_(o.broken_) { o.pool_ = nullptr; }
    Lease(const Lease&) = delete;
    Lease& operator=(const Lease&) = delete;
    Lease& operator=(Lease&&) = delete;
    ~Lease() {
      if (pool_) pool_->release(std::move(conn_), broken_);
    }
    nanodbc::connection& conn() { return conn_; }
    void markBroken() { broken_ = true; }  // do not reuse this connection

   private:
    ConnectionPool* pool_;
    nanodbc::connection conn_;
    bool broken_ = false;
  };

  ConnectionPool(std::string connectionString, std::size_t maxSize = 8, int acquireTimeoutSeconds = 15);

  Lease acquire();  // throws std::runtime_error if no connection frees up in time

 private:
  void release(nanodbc::connection&& conn, bool broken);

  std::string connStr_;
  std::size_t maxSize_;
  int timeoutSeconds_;
  std::size_t created_ = 0;
  std::deque<nanodbc::connection> idle_;
  std::mutex m_;
  std::condition_variable cv_;
};

}  // namespace db
