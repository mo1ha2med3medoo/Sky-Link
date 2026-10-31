#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "algorithms/graph.hpp"

using algo::Graph;
using algo::kInfinity;

namespace {

// Classic 6-node example. Shortest distances from node 0: 0, 7, 9, 20, 20, 11.
Graph classicGraph() {
  Graph g(6);
  g.addEdge(0, 1, 7);
  g.addEdge(0, 2, 9);
  g.addEdge(0, 5, 14);
  g.addEdge(1, 2, 10);
  g.addEdge(1, 3, 15);
  g.addEdge(2, 3, 11);
  g.addEdge(2, 5, 2);
  g.addEdge(3, 4, 6);
  g.addEdge(4, 5, 9);
  return g;
}

struct RandomGraph {
  Graph g;
};

Graph randomGraph(std::mt19937& rng, int minWeight, int maxWeight) {
  std::uniform_int_distribution<int> nDist(1, 40), wDist(minWeight, maxWeight), coin(0, 1);
  const int n = nDist(rng);
  Graph g(static_cast<std::size_t>(n));
  std::uniform_int_distribution<int> pick(0, n - 1);
  const int edges = std::uniform_int_distribution<int>(0, 3 * n)(rng);
  for (int i = 0; i < edges; ++i) g.addEdge(pick(rng), pick(rng), wDist(rng), coin(rng) == 1);
  return g;
}

// Bellman-Ford oracle: relax every arc n times.
std::vector<double> bellmanFord(const Graph& g, const std::vector<int>& sources) {
  std::vector<double> dist(g.nodeCount(), kInfinity);
  for (int s : sources) dist[s] = 0.0;
  for (std::size_t round = 0; round < g.nodeCount(); ++round)
    for (std::size_t u = 0; u < g.nodeCount(); ++u)
      if (dist[u] != kInfinity)
        for (const auto& e : g.neighbors(static_cast<int>(u)))
          if (dist[u] + e.weight < dist[e.to]) dist[e.to] = dist[u] + e.weight;
  return dist;
}

double cheapestArc(const Graph& g, int u, int v) {
  double best = kInfinity;
  for (const auto& e : g.neighbors(u))
    if (e.to == v && e.weight < best) best = e.weight;
  return best;
}

}  // namespace

TEST(Dijkstra, ClassicGraphDistancesAndPaths) {
  const Graph g = classicGraph();
  const auto r = algo::dijkstra(g, 0);
  const std::vector<double> expected = {0, 7, 9, 20, 20, 11};
  EXPECT_EQ(r.distance, expected);
  EXPECT_EQ(r.pathTo(4), (std::vector<int>{0, 2, 5, 4}));
  EXPECT_EQ(r.pathTo(3), (std::vector<int>{0, 2, 3}));
  EXPECT_EQ(r.pathTo(0), (std::vector<int>{0}));
}

TEST(Dijkstra, DisconnectedNodesAreUnreachable) {
  Graph g(5);
  g.addEdge(0, 1, 1);
  g.addEdge(3, 4, 2);
  const auto r = algo::dijkstra(g, 0);
  EXPECT_EQ(r.distance[1], 1.0);
  EXPECT_EQ(r.distance[2], kInfinity);
  EXPECT_EQ(r.distance[3], kInfinity);
  EXPECT_FALSE(r.reachable(2));
  EXPECT_TRUE(r.pathTo(2).empty());
  EXPECT_TRUE(r.pathTo(4).empty());
  EXPECT_FALSE(r.reachable(99));
  EXPECT_FALSE(r.reachable(-1));
}

TEST(Dijkstra, DirectedEdgesOnlyGoOneWay) {
  Graph g(3);
  g.addEdge(0, 1, 5, false);
  g.addEdge(1, 2, 5, false);
  EXPECT_EQ(algo::dijkstra(g, 0).distance[2], 10.0);
  const auto back = algo::dijkstra(g, 2);
  EXPECT_FALSE(back.reachable(0));
  EXPECT_FALSE(back.reachable(1));
}

TEST(Dijkstra, ZeroWeightParallelAndSelfLoopEdges) {
  Graph g(4);
  g.addEdge(0, 1, 0);
  g.addEdge(1, 2, 0);
  g.addEdge(0, 3, 10);
  g.addEdge(0, 3, 3);  // parallel edge, cheaper
  g.addEdge(2, 2, 4);  // self loop
  const auto r = algo::dijkstra(g, 0);
  EXPECT_EQ(r.distance[2], 0.0);
  EXPECT_EQ(r.distance[3], 3.0);
}

TEST(Dijkstra, InvalidInputThrows) {
  Graph g(3);
  EXPECT_THROW(g.addEdge(0, 1, -1), std::invalid_argument);
  EXPECT_THROW(g.addEdge(0, 1, std::nan("")), std::invalid_argument);
  EXPECT_THROW(g.addEdge(0, 1, kInfinity), std::invalid_argument);
  EXPECT_THROW(g.addEdge(0, 3, 1), std::out_of_range);
  EXPECT_THROW(g.addEdge(-1, 1, 1), std::out_of_range);
  EXPECT_THROW(algo::dijkstra(g, 5), std::out_of_range);
  EXPECT_THROW(g.neighbors(3), std::out_of_range);
}

TEST(Dijkstra, EmptyGraphAndNoSources) {
  const Graph empty(0);
  EXPECT_TRUE(algo::dijkstra(empty, std::vector<int>{}).distance.empty());
  Graph g(2);
  g.addEdge(0, 1, 1);
  const auto r = algo::dijkstra(g, std::vector<int>{});
  EXPECT_FALSE(r.reachable(0));
  EXPECT_FALSE(r.reachable(1));
}

TEST(Dijkstra, MultiSource) {
  Graph g(5);  // path 0-1-2-3-4, all weights 1
  for (int i = 0; i < 4; ++i) g.addEdge(i, i + 1, 1);
  const auto r = algo::dijkstra(g, std::vector<int>{0, 4});
  EXPECT_EQ(r.distance, (std::vector<double>{0, 1, 2, 1, 0}));
  const auto path = r.pathTo(3);
  ASSERT_FALSE(path.empty());
  EXPECT_EQ(path.front(), 4);
  EXPECT_EQ(path.back(), 3);
}

TEST(Dijkstra, MatchesBellmanFordOnRandomGraphs) {
  std::mt19937 rng(2024);
  for (int trial = 0; trial < 200; ++trial) {
    const Graph g = randomGraph(rng, 0, 20);  // includes zero-weight edges, directed and undirected
    std::uniform_int_distribution<int> pick(0, static_cast<int>(g.nodeCount()) - 1);
    const std::vector<int> sources = {pick(rng), pick(rng)};
    const auto fast = algo::dijkstra(g, sources);
    EXPECT_EQ(fast.distance, bellmanFord(g, sources));
    for (int v = 0; v < static_cast<int>(g.nodeCount()); ++v) {  // every returned path is valid and has the right length
      const auto path = fast.pathTo(v);
      if (!fast.reachable(v)) {
        EXPECT_TRUE(path.empty());
        continue;
      }
      ASSERT_FALSE(path.empty());
      EXPECT_EQ(path.back(), v);
      EXPECT_EQ(fast.distance[path.front()], 0.0);
      double sum = 0;
      for (std::size_t i = 0; i + 1 < path.size(); ++i) sum += cheapestArc(g, path[i], path[i + 1]);
      EXPECT_EQ(sum, fast.distance[v]);
    }
  }
}

TEST(MinHeap, PopsInSortedOrder) {
  std::mt19937 rng(5);
  std::uniform_int_distribution<int> dist(-500, 500);
  algo::MinHeap<int> heap;
  std::vector<int> values;
  for (int i = 0; i < 1000; ++i) {
    values.push_back(dist(rng));
    heap.push(values.back());
  }
  EXPECT_EQ(heap.size(), static_cast<std::size_t>(1000));
  std::sort(values.begin(), values.end());  // oracle
  for (int expected : values) {
    ASSERT_FALSE(heap.empty());
    EXPECT_EQ(heap.top(), expected);
    EXPECT_EQ(heap.pop(), expected);
  }
  EXPECT_TRUE(heap.empty());
}

TEST(Nearest, PredicateFalseEverywhereReturnsNothing) {
  const Graph g = classicGraph();
  EXPECT_TRUE(algo::nearestWithPredicate(g, 0, [](int) { return false; }, 3).empty());
}

TEST(Nearest, KZeroReturnsNothing) {
  const Graph g = classicGraph();
  EXPECT_TRUE(algo::nearestWithPredicate(g, 0, [](int) { return true; }, 0).empty());
}

TEST(Nearest, SourceItselfIsDistanceZero) {
  const Graph g = classicGraph();
  const auto res = algo::nearestWithPredicate(g, 0, [](int u) { return u == 0 || u == 5; }, 1);
  ASSERT_EQ(res.size(), static_cast<std::size_t>(1));
  EXPECT_EQ(res[0].node, 0);
  EXPECT_EQ(res[0].distance, 0.0);
  EXPECT_EQ(res[0].path, (std::vector<int>{0}));
}

TEST(Nearest, ReturnsMatchesInIncreasingDistanceWithPaths) {
  const Graph g = classicGraph();
  const auto res = algo::nearestWithPredicate(g, 0, [](int u) { return u == 3 || u == 4 || u == 1; }, 5);
  ASSERT_EQ(res.size(), static_cast<std::size_t>(3));  // fewer matches than k: returns all of them
  EXPECT_EQ(res[0].node, 1);
  EXPECT_EQ(res[0].distance, 7.0);
  EXPECT_EQ(res[1].node, 3);  // 3 and 4 tie at 20: lower index first
  EXPECT_EQ(res[2].node, 4);
  EXPECT_EQ(res[2].path, (std::vector<int>{0, 2, 5, 4}));
}

TEST(Nearest, MultipleSourcesAndDuplicates) {
  Graph g(5);
  for (int i = 0; i < 4; ++i) g.addEdge(i, i + 1, 1);
  const auto res = algo::nearestWithPredicate(g, std::vector<int>{0, 0, 4}, [](int u) { return u == 3; }, 1);
  ASSERT_EQ(res.size(), static_cast<std::size_t>(1));
  EXPECT_EQ(res[0].distance, 1.0);
  EXPECT_EQ(res[0].path, (std::vector<int>{4, 3}));
}

TEST(Nearest, MatchesBruteForceOnRandomGraphs) {
  std::mt19937 rng(99);
  for (int trial = 0; trial < 200; ++trial) {
    const Graph g = randomGraph(rng, 1, 20);  // positive weights: (distance, node) order is exact
    const int n = static_cast<int>(g.nodeCount());
    std::uniform_int_distribution<int> pick(0, n - 1), coin(0, 2), kDist(1, 6);
    std::vector<bool> match(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) match[static_cast<std::size_t>(i)] = coin(rng) == 0;
    const int source = pick(rng);
    const std::size_t k = static_cast<std::size_t>(kDist(rng));

    const auto full = algo::dijkstra(g, source);
    std::vector<std::pair<double, int>> expected;
    for (int v = 0; v < n; ++v)
      if (match[static_cast<std::size_t>(v)] && full.reachable(v)) expected.push_back({full.distance[v], v});
    std::sort(expected.begin(), expected.end());  // oracle
    if (expected.size() > k) expected.resize(k);

    const auto got = algo::nearestWithPredicate(g, source, [&](int u) { return match[static_cast<std::size_t>(u)]; }, k);
    ASSERT_EQ(got.size(), expected.size());
    for (std::size_t i = 0; i < got.size(); ++i) {
      EXPECT_EQ(got[i].node, expected[i].second);
      EXPECT_EQ(got[i].distance, expected[i].first);
      ASSERT_FALSE(got[i].path.empty());
      EXPECT_EQ(got[i].path.front(), source);
      EXPECT_EQ(got[i].path.back(), got[i].node);
    }
  }
}

TEST(Nearest, StopsEarlyInsteadOfScanningTheWholeGraph) {
  const int n = 100000;
  Graph g(n);
  for (int i = 0; i + 1 < n; ++i) g.addEdge(i, i + 1, 1);
  int calls = 0;
  const auto res = algo::nearestWithPredicate(g, 0, [&](int u) { ++calls; return u == 5; }, 1);
  ASSERT_EQ(res.size(), static_cast<std::size_t>(1));
  EXPECT_EQ(res[0].distance, 5.0);
  EXPECT_LE(calls, 7);  // visited nodes 0..5 only, not all 100000
}
