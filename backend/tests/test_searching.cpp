#include <algorithm>
#include <functional>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "algorithms/searching.hpp"

namespace {

std::vector<std::vector<int>> sortedDatasets() {
  std::vector<std::vector<int>> d;
  d.push_back({});
  d.push_back({5});
  d.push_back({1, 1, 1, 1});
  d.push_back({1, 2, 3, 4, 5});
  d.push_back({1, 2, 2, 2, 3, 3, 8, 8, 8, 8, 9});
  std::mt19937 rng(3);
  std::uniform_int_distribution<int> dist(0, 50);
  for (std::size_t n : {2, 10, 100, 1000}) {
    std::vector<int> v(n);
    for (int& x : v) x = dist(rng);
    std::sort(v.begin(), v.end());
    d.push_back(v);
  }
  return d;
}

std::size_t toIndex(const std::vector<int>& a, std::vector<int>::const_iterator it) {
  return static_cast<std::size_t>(it - a.begin());
}

struct Slot {
  int date;
  int id;
};

}  // namespace

TEST(Searching, LowerAndUpperBoundMatchStd) {
  for (const auto& a : sortedDatasets()) {
    for (int v = -2; v <= 55; ++v) {
      EXPECT_EQ(algo::lowerBound(a, v), toIndex(a, std::lower_bound(a.begin(), a.end(), v)));
      EXPECT_EQ(algo::upperBound(a, v), toIndex(a, std::upper_bound(a.begin(), a.end(), v)));
    }
  }
}

TEST(Searching, BinarySearchFindsFirstOccurrence) {
  for (const auto& a : sortedDatasets()) {
    for (int v = -2; v <= 55; ++v) {
      const auto r = algo::binarySearch(a, v);
      const bool exists = std::binary_search(a.begin(), a.end(), v);  // oracle
      EXPECT_EQ(r.has_value(), exists);
      if (r) {
        EXPECT_EQ(a[*r], v);
        EXPECT_TRUE(*r == 0 || a[*r - 1] != v);  // it is the first one
      }
    }
  }
}

TEST(Searching, BinarySearchEmptyAndBoundaries) {
  const std::vector<int> empty;
  EXPECT_FALSE(algo::binarySearch(empty, 1).has_value());
  const std::vector<int> a = {10, 20, 30};
  EXPECT_FALSE(algo::binarySearch(a, 5).has_value());
  EXPECT_FALSE(algo::binarySearch(a, 35).has_value());
  EXPECT_EQ(*algo::binarySearch(a, 10), static_cast<std::size_t>(0));
  EXPECT_EQ(*algo::binarySearch(a, 30), static_cast<std::size_t>(2));
}

TEST(Searching, WorksWithCustomComparator) {
  std::vector<int> a = {9, 7, 7, 5, 1};  // descending
  EXPECT_EQ(algo::lowerBound(a, 7, std::greater<int>()), static_cast<std::size_t>(1));
  EXPECT_EQ(algo::upperBound(a, 7, std::greater<int>()), static_cast<std::size_t>(3));
  EXPECT_EQ(*algo::binarySearch(a, 5, std::greater<int>()), static_cast<std::size_t>(3));
}

TEST(Searching, LowerBoundByKeyFindsFirstSlotOnOrAfterDate) {
  std::vector<Slot> slots = {{20, 0}, {20, 1}, {22, 2}, {25, 3}, {25, 4}, {30, 5}};
  auto date = [](const Slot& s) { return s.date; };
  EXPECT_EQ(algo::lowerBoundBy(slots, 19, date), static_cast<std::size_t>(0));
  EXPECT_EQ(algo::lowerBoundBy(slots, 20, date), static_cast<std::size_t>(0));
  EXPECT_EQ(algo::lowerBoundBy(slots, 21, date), static_cast<std::size_t>(2));
  EXPECT_EQ(algo::lowerBoundBy(slots, 25, date), static_cast<std::size_t>(3));
  EXPECT_EQ(algo::lowerBoundBy(slots, 31, date), slots.size());
}

TEST(Searching, LinearSearch) {
  const std::vector<int> a = {4, 8, 15, 16, 23, 42, 15};
  EXPECT_EQ(*algo::linearSearch(a, 15), static_cast<std::size_t>(2));  // first match
  EXPECT_FALSE(algo::linearSearch(a, 99).has_value());
  EXPECT_FALSE(algo::linearSearch(std::vector<int>{}, 1).has_value());
  const auto big = algo::linearFindIf(a, [](int x) { return x > 20; });
  ASSERT_TRUE(big.has_value());
  EXPECT_EQ(*big, static_cast<std::size_t>(4));
  EXPECT_FALSE(algo::linearFindIf(a, [](int x) { return x > 100; }).has_value());
}
