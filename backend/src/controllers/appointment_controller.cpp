#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"

void registerAppointmentRoutes(App& app, AppContext& ctx) {
  // Nearest centers (Dijkstra over the centers graph) that still have a free slot.
  CROW_ROUTE(app, "/appointments/nearest").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const int visaTypeId = *queryInt(req, "visaTypeId", true);
      const int cityId = *queryInt(req, "cityId", true);
      const int limit = queryInt(req, "limit", false, 1, 10).value_or(3);
      return jsonResponse(200, ctx.appointments.nearest(visaTypeId, cityId, static_cast<std::size_t>(limit)));
    });
  });

  CROW_ROUTE(app, "/appointments/slots").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const int centerId = *queryInt(req, "centerId", true);
      const int visaTypeId = *queryInt(req, "visaTypeId", true);
      const int limit = queryInt(req, "limit", false, 1, 100).value_or(30);
      return jsonResponse(200, ctx.appointments.upcomingSlots(centerId, visaTypeId, limit));
    });
  });

  // Hook for the admin panel (Task 7): call it after centers or connections change.
  CROW_ROUTE(app, "/admin/graph/reload").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      requireAuth(req, ctx, {"Admin"});
      ctx.catalog.reload();
      ctx.appointments.reloadGraph();
      nlohmann::json j;
      j["reloaded"] = true;
      return jsonResponse(200, j);
    });
  });
}
