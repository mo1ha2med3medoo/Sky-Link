#pragma once
#include <string>

#include <nanodbc/nanodbc.h>

namespace db {

struct CheckResult {
  bool ok;
  std::string message;
};

// Opens a connection and runs a trivial query. Used by GET /health.
inline CheckResult checkConnection(const std::string& connectionString) {
  try {
    nanodbc::connection conn(connectionString);
    auto result = nanodbc::execute(conn, "SELECT @@VERSION");
    std::string version;
    if (result.next()) version = result.get<std::string>(0);
    auto nl = version.find('\n');
    return {true, nl == std::string::npos ? version : version.substr(0, nl)};
  } catch (const std::exception& e) {
    return {false, e.what()};
  }
}

}  // namespace db
