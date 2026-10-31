#pragma once
// Hand-written searching algorithms (no std::binary_search / std::lower_bound / std::find).
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "algorithms/sorting.hpp"
#include "algorithms/text.hpp"

namespace algo {

// Index of the first element that is NOT ordered before `value` (first element >= value).
// Requires `a` sorted by cmp. Time O(log n), space O(1). Returns a.size() if none.
template <class T, class Cmp = std::less<T>>
std::size_t lowerBound(const std::vector<T>& a, const T& value, Cmp cmp = Cmp()) {
  std::size_t lo = 0, hi = a.size();
  while (lo < hi) {
    const std::size_t mid = lo + (hi - lo) / 2;
    if (cmp(a[mid], value)) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

// Index of the first element that is ordered AFTER `value` (first element > value). O(log n).
template <class T, class Cmp = std::less<T>>
std::size_t upperBound(const std::vector<T>& a, const T& value, Cmp cmp = Cmp()) {
  std::size_t lo = 0, hi = a.size();
  while (lo < hi) {
    const std::size_t mid = lo + (hi - lo) / 2;
    if (!cmp(value, a[mid])) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

// Binary search: index of the FIRST element equivalent to `value`, or nullopt. O(log n).
template <class T, class Cmp = std::less<T>>
std::optional<std::size_t> binarySearch(const std::vector<T>& a, const T& value, Cmp cmp = Cmp()) {
  const std::size_t i = lowerBound(a, value, cmp);
  if (i < a.size() && !cmp(value, a[i])) return i;
  return std::nullopt;
}

// First element whose key (proj(element)) is >= key, in a vector sorted by that key.
// Example: "first slot at or after a date". O(log n).
template <class T, class K, class Proj>
std::size_t lowerBoundBy(const std::vector<T>& a, const K& key, Proj proj) {
  std::size_t lo = 0, hi = a.size();
  while (lo < hi) {
    const std::size_t mid = lo + (hi - lo) / 2;
    if (proj(a[mid]) < key) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

// Linear search for unsorted or filtered data. O(n).
template <class T>
std::optional<std::size_t> linearSearch(const std::vector<T>& a, const T& value) {
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i] == value) return i;
  return std::nullopt;
}

template <class T, class Pred>
std::optional<std::size_t> linearFindIf(const std::vector<T>& a, Pred pred) {
  for (std::size_t i = 0; i < a.size(); ++i)
    if (pred(a[i])) return i;
  return std::nullopt;
}

// Search index for names (countries, cities, visas). Stores normalized text (see text.hpp),
// so matching ignores case, Arabic diacritics and alef/ya/ta-marbuta spelling variants.
// One id can have several texts (English and Arabic names); results are de-duplicated by id.
class PrefixIndex {
 public:
  static constexpr std::size_t kNoLimit = std::numeric_limits<std::size_t>::max();

  void add(const std::string& textValue, std::size_t id) {
    std::string key = text::normalize(textValue);
    if (key.empty()) return;
    entries_.push_back({std::move(key), id});
    built_ = false;
  }

  // Sorts the entries (merge sort). O(n log n). Call after the last add().
  void build() {
    mergeSort(entries_, [](const Entry& x, const Entry& y) {
      if (x.key != y.key) return x.key < y.key;
      return x.id < y.id;
    });
    built_ = true;
  }

  std::size_t size() const { return entries_.size(); }

  // Ids whose text STARTS with the query. Binary search finds the first candidate, then a short
  // scan collects the matches: O(log n + m). Results are ordered alphabetically by matched text.
  std::vector<std::size_t> findPrefix(const std::string& query, std::size_t limit = kNoLimit) const {
    requireBuilt();
    std::vector<std::size_t> result;
    const std::string q = text::normalize(query);
    if (q.empty() || limit == 0) return result;
    std::unordered_set<std::size_t> seen;
    std::size_t i = lowerBoundBy(entries_, q, [](const Entry& e) -> const std::string& { return e.key; });
    for (; i < entries_.size() && text::startsWith(entries_[i].key, q); ++i) {
      if (seen.insert(entries_[i].id).second) {
        result.push_back(entries_[i].id);
        if (result.size() >= limit) break;
      }
    }
    return result;
  }

  // Ids where EVERY query word is the beginning of some word of the text ("arab" finds
  // "Saudi Arabia"). Linear scan: O(n * L).
  std::vector<std::size_t> findKeywords(const std::string& query, std::size_t limit = kNoLimit) const {
    requireBuilt();
    std::vector<std::size_t> result;
    const std::vector<std::string> qt = text::tokenize(text::normalize(query));
    if (qt.empty() || limit == 0) return result;
    std::unordered_set<std::size_t> seen;
    for (const Entry& e : entries_) {
      if (seen.count(e.id)) continue;
      const std::vector<std::string> et = text::tokenize(e.key);
      bool all = true;
      for (const std::string& w : qt) {
        bool found = false;
        for (const std::string& t : et)
          if (text::startsWith(t, w)) { found = true; break; }
        if (!found) { all = false; break; }
      }
      if (all) {
        seen.insert(e.id);
        result.push_back(e.id);
        if (result.size() >= limit) break;
      }
    }
    return result;
  }

 private:
  struct Entry {
    std::string key;
    std::size_t id;
  };
  void requireBuilt() const {
    if (!built_) throw std::logic_error("PrefixIndex::build() must be called before searching");
  }
  std::vector<Entry> entries_;
  bool built_ = false;
};

}  // namespace algo
