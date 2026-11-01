#include "services/appointment_service.hpp"

#include <cmath>

#include "algorithms/searching.hpp"
#include "core/api_error.hpp"
#include "models/json_io.hpp"
#include "repositories/repositories.hpp"

void AppointmentService::reloadGraph() {
  auto fresh = std::make_shared<GraphSnapshot>();
  std::vector<ConnectionRow> edges;
  {
    auto lease = pool_.acquire();
    fresh->centers = repo::centers(lease.conn());
    edges = repo::connections(lease.conn());
  }
  fresh->graph = algo::Graph(fresh->centers.size());
  for (std::size_t i = 0; i < fresh->centers.size(); ++i) fresh->indexOfCenter[fresh->centers[i].id] = static_cast<int>(i);
  for (const ConnectionRow& e : edges) {
    auto a = fresh->indexOfCenter.find(e.from);
    auto b = fresh->indexOfCenter.find(e.to);
    if (a == fresh->indexOfCenter.end() || b == fresh->indexOfCenter.end()) continue;  // inactive center
    fresh->graph.addEdge(a->second, b->second, static_cast<double>(e.minutes));
  }
  std::lock_guard<std::mutex> lock(m_);
  graph_ = fresh;
}

std::shared_ptr<const GraphSnapshot> AppointmentService::graphSnapshot() {
  {
    std::lock_guard<std::mutex> lock(m_);
    if (graph_) return graph_;
  }
  reloadGraph();
  std::lock_guard<std::mutex> lock(m_);
  return graph_;
}

nlohmann::json AppointmentService::nearest(int visaTypeId, int cityId, std::size_t k) {
  auto cat = catalog_.snapshot();
  bool typeOk = false;
  for (const VisaType& t : cat->visaTypes) typeOk = typeOk || t.id == visaTypeId;
  if (!typeOk) throw ApiError(404, "VISA_TYPE_NOT_FOUND", "Visa type not found");
  const City* city = nullptr;
  for (const City& c : cat->cities)
    if (c.id == cityId) city = &c;
  if (!city) throw ApiError(404, "CITY_NOT_FOUND", "City not found");

  auto gs = graphSnapshot();
  std::vector<int> sources;  // every center in the user's city starts at distance 0
  for (std::size_t i = 0; i < gs->centers.size(); ++i)
    if (gs->centers[i].cityId == cityId) sources.push_back(static_cast<int>(i));
  if (sources.empty()) throw ApiError(404, "NO_CENTER_IN_CITY", "There is no application center in this city");

  // One query: all free slots of this visa type, sorted by center, date and time.
  std::vector<SlotRow> free;
  repo::DbNow now;
  {
    auto lease = pool_.acquire();
    free = repo::freeSlotsForType(lease.conn(), visaTypeId);
    now = repo::now(lease.conn());
  }
  std::vector<std::vector<SlotRow>> perCenter(gs->centers.size());
  for (const SlotRow& s : free) {
    auto it = gs->indexOfCenter.find(s.centerId);
    if (it != gs->indexOfCenter.end()) perCenter[static_cast<std::size_t>(it->second)].push_back(s);
  }

  // Binary search skips past slots: the first slot dated today or later, then past times today.
  std::vector<long long> firstFuture(gs->centers.size(), -1);
  for (std::size_t i = 0; i < perCenter.size(); ++i) {
    const std::vector<SlotRow>& v = perCenter[i];
    std::size_t pos = algo::lowerBoundBy(v, now.date, [](const SlotRow& s) -> const std::string& { return s.date; });
    while (pos < v.size() && v[pos].date == now.date && v[pos].time <= now.time) ++pos;
    if (pos < v.size()) firstFuture[i] = static_cast<long long>(pos);
  }

  // Dijkstra expands outward and stops at the first k centers that have a free future slot.
  const auto hits = algo::nearestWithPredicate(
      gs->graph, sources, [&](int node) { return firstFuture[static_cast<std::size_t>(node)] >= 0; }, k);

  nlohmann::json results = nlohmann::json::array();
  int rank = 0;
  for (const algo::NearestResult& h : hits) {
    const Center& c = gs->centers[static_cast<std::size_t>(h.node)];
    nlohmann::json path = nlohmann::json::array();
    for (int node : h.path) {
      const Center& pc = gs->centers[static_cast<std::size_t>(node)];
      nlohmann::json step;
      step["id"] = pc.id;
      step["code"] = pc.code;
      step["nameEn"] = pc.nameEn;
      step["nameAr"] = pc.nameAr;
      path.push_back(step);
    }
    const std::vector<SlotRow>& v = perCenter[static_cast<std::size_t>(h.node)];
    const std::size_t firstIdx = static_cast<std::size_t>(firstFuture[static_cast<std::size_t>(h.node)]);
    nlohmann::json nextSlots = nlohmann::json::array();
    for (std::size_t i = firstIdx, n = 0; i < v.size() && n < 3; ++i, ++n) nextSlots.push_back(jsonio::slotJson(v[i]));
    nlohmann::json item;
    item["rank"] = ++rank;
    item["center"] = jsonio::centerJson(c);
    item["routeMinutes"] = static_cast<long long>(std::llround(h.distance));
    item["path"] = path;
    item["earliestSlot"] = jsonio::slotJson(v[firstIdx]);
    item["nextSlots"] = nextSlots;
    results.push_back(item);
  }

  nlohmann::json out;
  out["visaTypeId"] = visaTypeId;
  out["fromCity"] = jsonio::cityJson(*city);
  out["results"] = results;
  out["serverTime"] = {{"date", now.date}, {"time", now.time}};
  return out;
}

nlohmann::json AppointmentService::upcomingSlots(int centerId, int visaTypeId, int limit) {
  auto cat = catalog_.snapshot();
  bool centerOk = false;
  for (const Center& c : cat->centers) centerOk = centerOk || c.id == centerId;
  if (!centerOk) throw ApiError(404, "CENTER_NOT_FOUND", "Center not found");
  std::vector<SlotRow> slots;
  {
    auto lease = pool_.acquire();
    slots = repo::upcomingFreeSlots(lease.conn(), centerId, visaTypeId, limit);
  }
  nlohmann::json arr = nlohmann::json::array();
  for (const SlotRow& s : slots) arr.push_back(jsonio::slotJson(s));
  return arr;
}
