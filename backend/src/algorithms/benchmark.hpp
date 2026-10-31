#pragma once
// Benchmarks every algorithm on growing input sizes and returns the result as a JSON string
// (used by benchmark.cpp now and by GET /admin/benchmarks later). No external dependencies.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "algorithms/graph.hpp"
#include "algorithms/searching.hpp"
#include "algorithms/sorting.hpp"

namespace algo::bench {

struct Point {
  std::size_t n;      // input size (elements or graph nodes)
  double ms;          // measured time in milliseconds (see Series::unit)
  std::size_t edges;  // graph edges (0 for non-graph series)
};

struct Series {
  std::string name, category, complexity, unit;
  bool reference = false;  // true = std library baseline, not used by the application
  std::vector<Point> points;
};

inline volatile std::size_t g_sink = 0;  // keeps the optimizer from deleting the measured work
inline void consume(std::size_t v) { g_sink = g_sink + v; }

template <class F>
double timeMs(F&& fn, int reps) {
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < reps; ++i) fn();
  const auto t1 = std::chrono::steady_clock::now();
  return std::chrono::duration<double, std::milli>(t1 - t0).count() / reps;
}

inline int repsFor(std::size_t n) { return n <= 1000 ? 30 : (n <= 10000 ? 8 : 3); }

inline std::vector<int> randomInts(std::size_t n, std::mt19937& rng) {
  std::uniform_int_distribution<int> dist(0, 1000000000);
  std::vector<int> v(n);
  for (int& x : v) x = dist(rng);
  return v;
}

inline Graph randomGraph(std::size_t nodes, std::mt19937& rng) {
  Graph g(nodes);
  std::uniform_int_distribution<int> w1(1, 20), w2(1, 100), pick(0, static_cast<int>(nodes) - 1);
  for (std::size_t i = 0; i + 1 < nodes; ++i)  // a chain keeps the graph connected
    g.addEdge(static_cast<int>(i), static_cast<int>(i + 1), w1(rng));
  for (std::size_t i = 0; i < 3 * nodes; ++i) g.addEdge(pick(rng), pick(rng), w2(rng));
  return g;
}

inline std::string jsonEscape(const std::string& s) {
  std::string out;
  for (char c : s) {
    if (c == '"' || c == '\\') out.push_back('\\');
    out.push_back(c);
  }
  return out;
}

inline std::string runBenchmarksJson(bool quick = false) {
  std::mt19937 rng(42);
  std::vector<std::size_t> arraySizes = {1000, 10000, 100000};
  std::vector<std::size_t> graphSizes = {1000, 10000};
  if (quick) {
    arraySizes = {1000, 10000};
    graphSizes = {500, 2000};
  }
  std::vector<Series> all;

  // ---- sorting ----
  auto benchSort = [&](const std::string& name, const std::string& complexity, bool reference, auto sorter) {
    Series s{name, "sorting", complexity, "ms per sort of n random integers", reference, {}};
    for (std::size_t n : arraySizes) {
      const std::vector<int> base = randomInts(n, rng);
      const int reps = repsFor(n);
      const double copyMs = timeMs([&] { std::vector<int> c = base; consume(c.size()); }, reps);
      const double totalMs = timeMs([&] { std::vector<int> c = base; sorter(c); consume(static_cast<std::size_t>(c[n / 2])); }, reps);
      s.points.push_back({n, std::max(0.0, totalMs - copyMs), 0});
    }
    all.push_back(std::move(s));
  };
  benchSort("mergeSort", "O(n log n)", false, [](std::vector<int>& v) { mergeSort(v); });
  benchSort("quickSort", "O(n log n) average", false, [](std::vector<int>& v) { quickSort(v); });
  benchSort("std::sort (reference only)", "O(n log n)", true, [](std::vector<int>& v) { std::sort(v.begin(), v.end()); });

  // ---- searching ----
  {
    Series bin{"binarySearch", "searching", "O(log n) per lookup", "ms for 10,000 lookups", false, {}};
    Series lin{"linearSearch", "searching", "O(n) per lookup", "ms for 100 worst-case lookups", false, {}};
    Series build{"prefixIndex build", "searching", "O(n log n)", "ms to index n names", false, {}};
    Series pre{"prefixSearch", "searching", "O(log n + m) per query", "ms for 1,000 queries (limit 10)", false, {}};
    for (std::size_t n : arraySizes) {
      std::vector<int> data = randomInts(n, rng);
      mergeSort(data);
      const std::vector<int> probes = randomInts(10000, rng);
      bin.points.push_back({n, timeMs([&] {
        std::size_t hits = 0;
        for (int p : probes) hits += binarySearch(data, p).has_value() ? 1 : 0;
        consume(hits);
      }, 5), 0});
      lin.points.push_back({n, timeMs([&] {
        std::size_t hits = 0;
        for (int q = 0; q < 100; ++q) hits += linearSearch(data, -1 - q).has_value() ? 1 : 0;  // never present
        consume(hits);
      }, 3), 0});

      std::vector<std::string> names;
      names.reserve(n);
      for (int v : randomInts(n, rng)) names.push_back("city-" + std::to_string(v));
      PrefixIndex index;
      for (std::size_t i = 0; i < n; ++i) index.add(names[i], i);
      build.points.push_back({n, timeMs([&] { index.build(); }, 1), 0});
      std::vector<std::string> queries;
      for (int q = 0; q < 1000; ++q) queries.push_back("city-" + std::to_string(q % 1000));
      pre.points.push_back({n, timeMs([&] {
        std::size_t total = 0;
        for (const std::string& q : queries) total += index.findPrefix(q, 10).size();
        consume(total);
      }, 3), 0});
    }
    all.push_back(std::move(bin));
    all.push_back(std::move(lin));
    all.push_back(std::move(build));
    all.push_back(std::move(pre));
  }

  // ---- graph ----
  {
    Series dj{"dijkstra", "graph", "O((V + E) log V)", "ms for one full single-source run", false, {}};
    Series nr{"nearestWithPredicate (k=3)", "graph", "O((V + E) log V) worst case, stops early",
              "ms per query (average of 100 random sources)", false, {}};
    for (std::size_t nodes : graphSizes) {
      const Graph g = randomGraph(nodes, rng);
      std::uniform_int_distribution<int> pick(0, static_cast<int>(nodes) - 1);
      dj.points.push_back({nodes, timeMs([&] {
        const ShortestPaths r = dijkstra(g, pick(rng));
        consume(static_cast<std::size_t>(r.distance[nodes - 1]));
      }, nodes <= 1000 ? 20 : 5), g.edgeCount()});
      nr.points.push_back({nodes, timeMs([&] {
        for (int q = 0; q < 100; ++q) {
          const auto res = nearestWithPredicate(g, pick(rng), [](int u) { return u % 100 == 0; }, 3);
          consume(res.size());
        }
      }, 3) / 100.0, g.edgeCount()});
    }
    all.push_back(std::move(dj));
    all.push_back(std::move(nr));
  }

  // ---- JSON ----
  std::ostringstream out;
  out << std::fixed << std::setprecision(4);
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &now);
#else
  gmtime_r(&now, &tm);
#endif
  char stamp[32];
  std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%SZ", &tm);
#ifdef NDEBUG
  const char* build = "release";
#else
  const char* build = "debug";
#endif
  out << "{\n  \"generatedAt\": \"" << stamp << "\",\n  \"buildType\": \"" << build << "\",\n  \"quick\": "
      << (quick ? "true" : "false") << ",\n  \"seed\": 42,\n  \"algorithms\": [\n";
  for (std::size_t a = 0; a < all.size(); ++a) {
    const Series& s = all[a];
    out << "    {\"name\": \"" << jsonEscape(s.name) << "\", \"category\": \"" << s.category
        << "\", \"complexity\": \"" << jsonEscape(s.complexity) << "\", \"unit\": \"" << jsonEscape(s.unit)
        << "\", \"reference\": " << (s.reference ? "true" : "false") << ", \"points\": [";
    for (std::size_t p = 0; p < s.points.size(); ++p) {
      out << "{\"n\": " << s.points[p].n << ", \"ms\": " << s.points[p].ms;
      if (s.points[p].edges) out << ", \"edges\": " << s.points[p].edges;
      out << "}" << (p + 1 < s.points.size() ? ", " : "");
    }
    out << "]}" << (a + 1 < all.size() ? ",\n" : "\n");
  }
  out << "  ]\n}\n";
  return out.str();
}

}  // namespace algo::bench
