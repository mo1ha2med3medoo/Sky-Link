#pragma once
// Search, filter and sort of the admin applications table. Uses the project's own algorithms:
// PrefixIndex for the search and mergeSort / quickSort for the order.
#include <string>
#include <unordered_set>
#include <vector>

#include "algorithms/searching.hpp"
#include "algorithms/sorting.hpp"
#include "models/models.hpp"

struct BookingQuery {
  std::string q, status;
  std::string sortBy = "createdAt";   // createdAt | appointmentDate | status | fee | reference | applicant | country
  std::string order = "desc";         // asc | desc
  std::string algorithm = "merge";    // merge | quick
};

inline bool validSortKey(const std::string& k) {
  return k == "createdAt" || k == "appointmentDate" || k == "status" || k == "fee" || k == "reference" || k == "applicant" || k == "country";
}

inline std::vector<AdminBookingRow> selectBookings(const std::vector<AdminBookingRow>& all, const BookingQuery& query) {
  std::vector<AdminBookingRow> rows;
  for (const auto& r : all)
    if (query.status.empty() || r.status == query.status) rows.push_back(r);

  if (!query.q.empty()) {
    algo::PrefixIndex index;
    for (std::size_t i = 0; i < rows.size(); ++i) {
      index.add(rows[i].reference, i);
      index.add(rows[i].applicantName, i);
      index.add(rows[i].userEmail, i);
      index.add(rows[i].passport, i);
    }
    index.build();
    std::unordered_set<std::size_t> hit;
    for (std::size_t i : index.findPrefix(query.q)) hit.insert(i);
    for (std::size_t i : index.findKeywords(query.q)) hit.insert(i);
    std::vector<AdminBookingRow> kept;
    for (std::size_t i = 0; i < rows.size(); ++i)
      if (hit.count(i)) kept.push_back(rows[i]);
    rows.swap(kept);
  }

  const std::string key = query.sortBy;
  const bool desc = query.order == "desc";
  auto sign = [](int c) { return c < 0 ? -1 : (c > 0 ? 1 : 0); };
  auto cmp = [key, desc, sign](const AdminBookingRow& a, const AdminBookingRow& b) {
    int c = 0;
    if (key == "fee") c = a.fee < b.fee ? -1 : (a.fee > b.fee ? 1 : 0);
    else if (key == "createdAt") c = sign(a.createdAt.compare(b.createdAt));
    else if (key == "appointmentDate") c = sign((a.appointmentDate + " " + a.appointmentTime).compare(b.appointmentDate + " " + b.appointmentTime));
    else if (key == "status") c = sign(a.status.compare(b.status));
    else if (key == "reference") c = sign(a.reference.compare(b.reference));
    else if (key == "applicant") c = sign(a.applicantName.compare(b.applicantName));
    else if (key == "country") c = sign(a.countryNameEn.compare(b.countryNameEn));
    if (c != 0) return desc ? c > 0 : c < 0;
    return a.id < b.id;  // deterministic tie-break
  };
  if (query.algorithm == "quick") algo::quickSort(rows, cmp);
  else algo::mergeSort(rows, cmp);
  return rows;
}
