#pragma once
// Turns a result set into a JSON array of objects. `spec` names the columns in order, "<type>:<key>":
//   i int | d decimal | s ASCII text | n Unicode text (read through nvarcharOut) | b bool
//   e.g. "i:id,s:code,n:nameEn,d:fee,b:isActive"
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "db/query.hpp"

namespace db {

inline nlohmann::json rowsToJson(nanodbc::result& r, const std::string& spec) {
  struct Col {
    char type;
    std::string key;
  };
  std::vector<Col> cols;
  std::size_t start = 0;
  while (start <= spec.size()) {
    std::size_t comma = spec.find(',', start);
    if (comma == std::string::npos) comma = spec.size();
    const std::string part = spec.substr(start, comma - start);
    if (part.size() > 2 && part[1] == ':') cols.push_back({part[0], part.substr(2)});
    start = comma + 1;
  }
  nlohmann::json out = nlohmann::json::array();
  while (r.next()) {
    nlohmann::json row = nlohmann::json::object();
    for (std::size_t i = 0; i < cols.size(); ++i) {
      const short c = static_cast<short>(i);
      switch (cols[i].type) {
        case 'i': row[cols[i].key] = num(r, c); break;
        case 'd': row[cols[i].key] = dbl(r, c); break;
        case 'b': row[cols[i].key] = num(r, c) != 0; break;
        case 'n': row[cols[i].key] = ntext(r, c); break;
        default: row[cols[i].key] = str(r, c); break;
      }
    }
    out.push_back(row);
  }
  return out;
}

inline nlohmann::json queryJson(Query& q, const std::string& spec) {
  nanodbc::result r = q.run();
  return rowsToJson(r, spec);
}

}  // namespace db
