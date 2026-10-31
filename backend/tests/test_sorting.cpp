#include <algorithm>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "algorithms/sorting.hpp"

namespace {

std::vector<int> randomVector(std::size_t n, unsigned seed, int lo, int hi) {
  std::mt19937 rng(seed);
  std::uniform_int_distribution<int> dist(lo, hi);
  std::vector<int> v(n);
  for (int& x : v) x = dist(rng);
  return v;
}

// empty, single, tiny, all equal, sorted, reverse, many duplicates, random of many sizes, patterns
std::vector<std::vector<int>> datasets() {
  std::vector<std::vector<int>> d;
  d.push_back({});
  d.push_back({42});
  d.push_back({1, 2});
  d.push_back({2, 1});
  d.push_back(std::vector<int>(40, 7));
  std::vector<int> asc(300), desc(300);
  for (int i = 0; i < 300; ++i) {
    asc[i] = i;
    desc[i] = 300 - i;
  }
  d.push_back(asc);
  d.push_back(desc);
  d.push_back(randomVector(1000, 1, 0, 5));  // heavy duplicates
  for (std::size_t n : {2, 3, 15, 16, 17, 18, 31, 32, 33, 100, 1000, 5000})
    for (unsigned seed = 1; seed <= 3; ++seed) d.push_back(randomVector(n, seed * 31 + static_cast<unsigned>(n), -1000, 1000));
  std::vector<int> pipe;  // organ pipe: up then down
  for (int i = 0; i < 1000; ++i) pipe.push_back(i);
  for (int i = 1000; i > 0; --i) pipe.push_back(i);
  d.push_back(pipe);
  std::vector<int> saw;  // sawtooth
  for (int i = 0; i < 2000; ++i) saw.push_back(i % 37);
  d.push_back(saw);
  return d;
}

struct Item {
  int key;
  int id;
  bool operator==(const Item& o) const { return key == o.key && id == o.id; }
};

}  // namespace

TEST(Sorting, MergeSortMatchesStdSort) {
  for (const auto& original : datasets()) {
    std::vector<int> mine = original, expected = original;
    algo::mergeSort(mine);
    std::sort(expected.begin(), expected.end());  // oracle (tests only)
    EXPECT_EQ(mine, expected);
  }
}

TEST(Sorting, QuickSortMatchesStdSort) {
  for (const auto& original : datasets()) {
    std::vector<int> mine = original, expected = original;
    algo::quickSort(mine);
    std::sort(expected.begin(), expected.end());
    EXPECT_EQ(mine, expected);
  }
}

TEST(Sorting, CustomComparatorDescending) {
  for (const auto& original : datasets()) {
    std::vector<int> a = original, b = original, expected = original;
    algo::mergeSort(a, std::greater<int>());
    algo::quickSort(b, std::greater<int>());
    std::sort(expected.begin(), expected.end(), std::greater<int>());
    EXPECT_EQ(a, expected);
    EXPECT_EQ(b, expected);
  }
}

TEST(Sorting, MergeSortIsStable) {
  std::mt19937 rng(7);
  std::uniform_int_distribution<int> key(0, 9);
  std::vector<Item> items;
  for (int i = 0; i < 2000; ++i) items.push_back({key(rng), i});
  std::vector<Item> expected = items;
  auto byKey = [](const Item& a, const Item& b) { return a.key < b.key; };
  algo::mergeSort(items, byKey);
  std::stable_sort(expected.begin(), expected.end(), byKey);  // oracle
  EXPECT_EQ(items, expected);
}

TEST(Sorting, QuickSortSortsAndKeepsAllElements) {
  std::mt19937 rng(11);
  std::uniform_int_distribution<int> key(0, 20);
  std::vector<Item> items;
  for (int i = 0; i < 3000; ++i) items.push_back({key(rng), i});
  algo::quickSort(items, [](const Item& a, const Item& b) { return a.key < b.key; });
  for (std::size_t i = 1; i < items.size(); ++i) EXPECT_LE(items[i - 1].key, items[i].key);
  std::vector<int> ids;
  for (const Item& it : items) ids.push_back(it.id);
  std::sort(ids.begin(), ids.end());
  for (int i = 0; i < 3000; ++i) ASSERT_EQ(ids[i], i);  // every original element still present once
}

TEST(Sorting, StringsEnglishAndArabic) {
  std::vector<std::string> words = {"Turkey", "Egypt", "اليونان", "Saudi Arabia", "تركيا", "", "Japan", "الأردن", "egypt"};
  std::vector<std::string> a = words, b = words, expected = words;
  algo::mergeSort(a);
  algo::quickSort(b);
  std::sort(expected.begin(), expected.end());
  EXPECT_EQ(a, expected);
  EXPECT_EQ(b, expected);
}

TEST(Sorting, LargeInputsDoNotBlowUp) {
  const std::size_t n = 200000;
  std::vector<int> sorted(n), reversed(n), equal(n, 5);
  for (std::size_t i = 0; i < n; ++i) {
    sorted[i] = static_cast<int>(i);
    reversed[i] = static_cast<int>(n - i);
  }
  for (auto* v : {&sorted, &reversed, &equal}) {
    std::vector<int> m = *v, q = *v, expected = *v;
    algo::mergeSort(m);
    algo::quickSort(q);
    std::sort(expected.begin(), expected.end());
    EXPECT_EQ(m, expected);
    EXPECT_EQ(q, expected);
  }
}
