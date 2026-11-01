#pragma once
// Small wrapper around a prepared nanodbc statement: bind values in order with i() d() s() null(),
// then run(). Bound values are kept alive until the statement is executed.
// Every database error is re-thrown with the SQL text (and the parameter number when binding)
// appended, so a failing statement is easy to find.
#include <deque>
#include <stdexcept>
#include <string>

#include <nanodbc/nanodbc.h>

#include "db/sql_text.hpp"

namespace db {

class Query {
 public:
  Query(nanodbc::connection& conn, const std::string& sql) : sql_(sql), stmt_(prepare(conn, sql)) {}

  Query& i(int v) {
    ints_.push_back(v);
    bindWith([&] { stmt_.bind(idx_, &ints_.back()); });
    return *this;
  }
  Query& d(double v) {
    doubles_.push_back(v);
    bindWith([&] { stmt_.bind(idx_, &doubles_.back()); });
    return *this;
  }
  Query& s(const std::string& v) {  // ASCII text only (emails, codes, dates); use nlit() for Unicode
    strs_.push_back(v);
    bindWith([&] { stmt_.bind(idx_, strs_.back().c_str()); });
    return *this;
  }
  Query& null() {
    bindWith([&] { stmt_.bind_null(idx_); });
    return *this;
  }

  nanodbc::result run() {
    try {
      return nanodbc::execute(stmt_);
    } catch (const std::exception& e) {
      throw withSql(e, "executing");
    }
  }

 private:
  static std::string shorten(const std::string& sql) { return sql.size() > 500 ? sql.substr(0, 500) + "..." : sql; }

  std::runtime_error withSql(const std::exception& e, const std::string& what) const {
    return std::runtime_error(std::string(e.what()) + "\n  while " + what + ": " + shorten(sql_));
  }

  static nanodbc::statement prepare(nanodbc::connection& conn, const std::string& sql) {
    try {
      return nanodbc::statement(conn, sql);
    } catch (const std::exception& e) {
      throw std::runtime_error(std::string(e.what()) + "\n  while preparing: " + shorten(sql));
    }
  }

  template <class F>
  void bindWith(F&& f) {
    try {
      f();
    } catch (const std::exception& e) {
      throw withSql(e, "binding parameter " + std::to_string(idx_ + 1) + " of");
    }
    ++idx_;
  }

  std::string sql_;
  nanodbc::statement stmt_;
  short idx_ = 0;
  std::deque<int> ints_;
  std::deque<double> doubles_;
  std::deque<std::string> strs_;
};

inline std::string str(nanodbc::result& r, short c) { return r.is_null(c) ? std::string() : r.get<std::string>(c); }
inline int num(nanodbc::result& r, short c) { return r.is_null(c) ? 0 : r.get<int>(c); }
inline double dbl(nanodbc::result& r, short c) { return r.is_null(c) ? 0.0 : r.get<double>(c); }
inline std::string ntext(nanodbc::result& r, short c) { return fromHexUtf16(str(r, c)); }

}  // namespace db
