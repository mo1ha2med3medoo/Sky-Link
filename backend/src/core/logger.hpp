#pragma once
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace logx {

enum class Level { Info, Warn, Error };

inline void log(Level level, const std::string& msg) {
  static std::mutex m;
  std::lock_guard<std::mutex> lock(m);
  auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  const char* tag = level == Level::Info ? "INFO " : level == Level::Warn ? "WARN " : "ERROR";
  std::ostream& out = level == Level::Error ? std::cerr : std::cout;
  out << std::put_time(&tm, "%Y-%m-%d %H:%M:%S") << " [" << tag << "] " << msg << std::endl;
}

inline void info(const std::string& m) { log(Level::Info, m); }
inline void warn(const std::string& m) { log(Level::Warn, m); }
inline void error(const std::string& m) { log(Level::Error, m); }

}  // namespace logx
