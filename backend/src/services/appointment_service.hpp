#pragma once
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "algorithms/graph.hpp"
#include "db/pool.hpp"
#include "models/models.hpp"
#include "services/catalog_service.hpp"

// The centers graph kept in memory: node i is centers[i]; edges are travel minutes.
struct GraphSnapshot {
  algo::Graph graph;
  std::vector<Center> centers;
  std::unordered_map<int, int> indexOfCenter;  // CenterId -> node index
};

class AppointmentService {
 public:
  AppointmentService(db::ConnectionPool& pool, CatalogService& catalog) : pool_(pool), catalog_(catalog) {}

  void reloadGraph();  // call at start-up and after an admin changes centers or connections

  // The k nearest centers (by travel time from the user's city) that still have a free slot.
  nlohmann::json nearest(int visaTypeId, int cityId, std::size_t k);
  // Upcoming free slots of one center for the booking wizard.
  nlohmann::json upcomingSlots(int centerId, int visaTypeId, int limit);

 private:
  std::shared_ptr<const GraphSnapshot> graphSnapshot();

  db::ConnectionPool& pool_;
  CatalogService& catalog_;
  std::mutex m_;
  std::shared_ptr<const GraphSnapshot> graph_;
};
