#pragma once
// Weighted graph, binary min-heap and Dijkstra's algorithm (hand-written, no graph library).
// Nodes are 0..n-1; the API maps database center ids to these indexes.
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace algo {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

struct Edge {
  int to;
  double weight;
};

// Adjacency-list graph. Space O(V + E). Weights must be finite and >= 0 (Dijkstra requirement).
class Graph {
 public:
  explicit Graph(std::size_t nodeCount = 0) : adj_(nodeCount) {}

  std::size_t nodeCount() const { return adj_.size(); }
  std::size_t edgeCount() const { return edgeCount_; }  // an undirected edge counts once
  bool hasNode(int u) const { return u >= 0 && static_cast<std::size_t>(u) < adj_.size(); }

  void addEdge(int from, int to, double weight, bool undirected = true) {
    checkNode(from);
    checkNode(to);
    if (!(weight >= 0.0) || weight == kInfinity)
      throw std::invalid_argument("edge weight must be finite and >= 0");
    adj_[from].push_back({to, weight});
    if (undirected && from != to) adj_[to].push_back({from, weight});
    ++edgeCount_;
  }

  const std::vector<Edge>& neighbors(int u) const {
    checkNode(u);
    return adj_[u];
  }

 private:
  void checkNode(int u) const {
    if (!hasNode(u)) throw std::out_of_range("graph node index out of range");
  }
  std::vector<std::vector<Edge>> adj_;
  std::size_t edgeCount_ = 0;
};

// Binary min-heap stored in a vector. push/pop O(log n), top O(1).
template <class T, class Cmp = std::less<T>>
class MinHeap {
 public:
  explicit MinHeap(Cmp cmp = Cmp()) : cmp_(cmp) {}
  bool empty() const { return data_.empty(); }
  std::size_t size() const { return data_.size(); }
  const T& top() const { return data_.front(); }  // precondition: not empty

  void push(T value) {
    data_.push_back(std::move(value));
    siftUp(data_.size() - 1);
  }

  T pop() {  // precondition: not empty
    T result = std::move(data_.front());
    if (data_.size() > 1) data_.front() = std::move(data_.back());
    data_.pop_back();
    if (!data_.empty()) siftDown(0);
    return result;
  }

 private:
  void siftUp(std::size_t i) {
    while (i > 0) {
      const std::size_t p = (i - 1) / 2;
      if (!cmp_(data_[i], data_[p])) break;
      std::swap(data_[i], data_[p]);
      i = p;
    }
  }
  void siftDown(std::size_t i) {
    const std::size_t n = data_.size();
    for (;;) {
      const std::size_t l = 2 * i + 1, r = l + 1;
      std::size_t smallest = i;
      if (l < n && cmp_(data_[l], data_[smallest])) smallest = l;
      if (r < n && cmp_(data_[r], data_[smallest])) smallest = r;
      if (smallest == i) break;
      std::swap(data_[i], data_[smallest]);
      i = smallest;
    }
  }
  std::vector<T> data_;
  Cmp cmp_;
};

struct ShortestPaths {
  std::vector<double> distance;  // kInfinity when unreachable
  std::vector<int> parent;       // -1 for sources and unreachable nodes

  bool reachable(int node) const {
    return node >= 0 && static_cast<std::size_t>(node) < distance.size() && distance[node] != kInfinity;
  }

  // Nodes from a source to `target` (inclusive), or empty when unreachable. O(path length).
  std::vector<int> pathTo(int target) const {
    std::vector<int> path;
    if (!reachable(target)) return path;
    for (int v = target; v != -1; v = parent[v]) path.push_back(v);
    for (std::size_t i = 0, j = path.size(); i + 1 < j; ++i, --j) std::swap(path[i], path[j - 1]);  // reverse
    return path;
  }
};

// Dijkstra from one or more sources (all start at distance 0).
// Time O((V + E) log V) with a binary heap and lazy deletion, space O(V + E).
// Ties are broken by node index, so results are deterministic.
inline ShortestPaths dijkstra(const Graph& g, const std::vector<int>& sources) {
  const std::size_t n = g.nodeCount();
  ShortestPaths r;
  r.distance.assign(n, kInfinity);
  r.parent.assign(n, -1);
  using Item = std::pair<double, int>;  // (distance, node)
  MinHeap<Item> heap;
  for (int s : sources) {
    if (!g.hasNode(s)) throw std::out_of_range("dijkstra: source node out of range");
    if (r.distance[s] != 0.0) {
      r.distance[s] = 0.0;
      heap.push({0.0, s});
    }
  }
  while (!heap.empty()) {
    const Item item = heap.pop();
    const double d = item.first;
    const int u = item.second;
    if (d > r.distance[u]) continue;  // stale entry
    for (const Edge& e : g.neighbors(u)) {
      const double nd = d + e.weight;
      if (nd < r.distance[e.to]) {
        r.distance[e.to] = nd;
        r.parent[e.to] = u;
        heap.push({nd, e.to});
      }
    }
  }
  return r;
}

inline ShortestPaths dijkstra(const Graph& g, int source) {
  return dijkstra(g, std::vector<int>{source});
}

struct NearestResult {
  int node;
  double distance;
  std::vector<int> path;  // from the closest source to node
};

// Expands outward in increasing distance and returns the first k nodes for which pred(node)
// is true (for the project: "centers that have a free slot"). It stops as soon as k nodes are
// found, so it usually touches only a small part of the graph.
// Worst case O((V + E) log V) (when few or no nodes match); results are ordered by (distance, node).
template <class Pred>
std::vector<NearestResult> nearestWithPredicate(const Graph& g, const std::vector<int>& sources,
                                                Pred pred, std::size_t k) {
  std::vector<NearestResult> found;
  if (k == 0) return found;
  const std::size_t n = g.nodeCount();
  std::vector<double> dist(n, kInfinity);
  std::vector<int> parent(n, -1);
  using Item = std::pair<double, int>;
  MinHeap<Item> heap;
  for (int s : sources) {
    if (!g.hasNode(s)) throw std::out_of_range("nearestWithPredicate: source node out of range");
    if (dist[s] != 0.0) {
      dist[s] = 0.0;
      heap.push({0.0, s});
    }
  }
  while (!heap.empty()) {
    const Item item = heap.pop();
    const double d = item.first;
    const int u = item.second;
    if (d > dist[u]) continue;  // stale entry
    if (pred(u)) {              // u is final here: nothing closer can change it
      std::vector<int> path;
      for (int v = u; v != -1; v = parent[v]) path.push_back(v);
      for (std::size_t i = 0, j = path.size(); i + 1 < j; ++i, --j) std::swap(path[i], path[j - 1]);
      found.push_back({u, d, std::move(path)});
      if (found.size() == k) return found;
    }
    for (const Edge& e : g.neighbors(u)) {
      const double nd = d + e.weight;
      if (nd < dist[e.to]) {
        dist[e.to] = nd;
        parent[e.to] = u;
        heap.push({nd, e.to});
      }
    }
  }
  return found;
}

template <class Pred>
std::vector<NearestResult> nearestWithPredicate(const Graph& g, int source, Pred pred, std::size_t k) {
  return nearestWithPredicate(g, std::vector<int>{source}, pred, k);
}

}  // namespace algo
