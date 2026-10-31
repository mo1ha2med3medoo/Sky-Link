#pragma once
// Hand-written sorting algorithms (no std::sort). Used by the API to sort visa results,
// centers by distance, admin booking lists and the support ticket queue.
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace algo {
namespace detail {

constexpr std::size_t kInsertionCutoff = 16;

// Stable insertion sort on a[lo, hi). O(k^2) for k elements, fast for tiny ranges.
template <class T, class Cmp>
void insertionSort(std::vector<T>& a, std::size_t lo, std::size_t hi, Cmp& cmp) {
  for (std::size_t i = lo + 1; i < hi; ++i) {
    T key = std::move(a[i]);
    std::size_t j = i;
    while (j > lo && cmp(key, a[j - 1])) {
      a[j] = std::move(a[j - 1]);
      --j;
    }
    a[j] = std::move(key);
  }
}

// Top-down merge sort on a[lo, hi) using buf as scratch space (same size as a).
// Stable: on ties the element from the left half is taken first.
template <class T, class Cmp>
void mergeSortRec(std::vector<T>& a, std::vector<T>& buf, std::size_t lo, std::size_t hi, Cmp& cmp) {
  if (hi - lo <= kInsertionCutoff) {
    insertionSort(a, lo, hi, cmp);
    return;
  }
  const std::size_t mid = lo + (hi - lo) / 2;
  mergeSortRec(a, buf, lo, mid, cmp);
  mergeSortRec(a, buf, mid, hi, cmp);
  if (!cmp(a[mid], a[mid - 1])) return;  // halves already in order
  std::size_t i = lo, j = mid, k = lo;
  while (i < mid && j < hi) {
    if (cmp(a[j], a[i])) buf[k++] = std::move(a[j++]);
    else buf[k++] = std::move(a[i++]);
  }
  while (i < mid) buf[k++] = std::move(a[i++]);
  while (j < hi) buf[k++] = std::move(a[j++]);
  for (k = lo; k < hi; ++k) a[k] = std::move(buf[k]);
}

template <class T, class Cmp>
const T& medianOfThree(const T& a, const T& b, const T& c, Cmp& cmp) {
  if (cmp(a, b)) {
    if (cmp(b, c)) return b;
    return cmp(a, c) ? c : a;
  }
  if (cmp(a, c)) return a;
  return cmp(b, c) ? c : b;
}

// Quick sort on a[lo, hi): median-of-three pivot + 3-way partition (handles many equal keys),
// recurses into the smaller side and loops on the larger (stack depth O(log n)).
// If recursion gets suspiciously deep (adversarial input) it falls back to merge sort,
// so the worst case is O(n log n) instead of O(n^2).
template <class T, class Cmp>
void quickSortRec(std::vector<T>& a, std::vector<T>& buf, std::size_t lo, std::size_t hi,
                  int depthLimit, Cmp& cmp) {
  while (hi - lo > kInsertionCutoff) {
    if (depthLimit == 0) {
      if (buf.size() != a.size()) buf = a;
      mergeSortRec(a, buf, lo, hi, cmp);
      return;
    }
    --depthLimit;
    const std::size_t mid = lo + (hi - lo) / 2;
    const T pivot = medianOfThree(a[lo], a[mid], a[hi - 1], cmp);  // copy: elements move below
    std::size_t lt = lo, i = lo, gt = hi;
    while (i < gt) {
      if (cmp(a[i], pivot)) {
        std::swap(a[lt++], a[i++]);
      } else if (cmp(pivot, a[i])) {
        std::swap(a[i], a[--gt]);
      } else {
        ++i;
      }
    }
    // [lo, lt) < pivot, [lt, gt) == pivot, [gt, hi) > pivot
    if (lt - lo < hi - gt) {
      quickSortRec(a, buf, lo, lt, depthLimit, cmp);
      lo = gt;
    } else {
      quickSortRec(a, buf, gt, hi, depthLimit, cmp);
      hi = lt;
    }
  }
  insertionSort(a, lo, hi, cmp);
}

}  // namespace detail

// Merge sort. Time O(n log n) in every case, extra space O(n), STABLE.
// cmp(a, b) must return true when a should come before b.
template <class T, class Cmp = std::less<T>>
void mergeSort(std::vector<T>& v, Cmp cmp = Cmp()) {
  if (v.size() < 2) return;
  std::vector<T> buf = v;
  detail::mergeSortRec(v, buf, 0, v.size(), cmp);
}

// Quick sort. Average O(n log n), worst case O(n log n) thanks to the merge-sort fallback,
// extra space O(log n) (plus O(n) only if the fallback triggers). NOT stable.
template <class T, class Cmp = std::less<T>>
void quickSort(std::vector<T>& v, Cmp cmp = Cmp()) {
  if (v.size() < 2) return;
  int depthLimit = 0;
  for (std::size_t n = v.size(); n > 1; n >>= 1) depthLimit += 2;  // 2 * floor(log2 n)
  std::vector<T> buf;  // only filled if the fallback is needed
  detail::quickSortRec(v, buf, 0, v.size(), depthLimit, cmp);
}

}  // namespace algo
