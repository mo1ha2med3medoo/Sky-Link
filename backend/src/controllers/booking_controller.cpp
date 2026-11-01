#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "core/json_util.hpp"

void registerBookingRoutes(App& app, AppContext& ctx) {
  CROW_ROUTE(app, "/bookings").methods("GET"_method, "POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      if (req.method == "POST"_method) {
        const CreateBookingInput in = ctx.bookings.parseCreate(parseJsonBody(req));
        return jsonResponse(201, ctx.bookings.create(claims.userId, in));
      }
      return jsonResponse(200, ctx.bookings.list(claims.userId));
    });
  });

  CROW_ROUTE(app, "/bookings/<int>").methods("GET"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      return jsonResponse(200, ctx.bookings.get(id, claims.userId, claims.role));
    });
  });

  CROW_ROUTE(app, "/bookings/<int>/cancel").methods("POST"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      return jsonResponse(200, ctx.bookings.cancel(id, claims.userId, claims.role));
    });
  });

  CROW_ROUTE(app, "/bookings/<int>/reschedule").methods("POST"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      const nlohmann::json body = parseJsonBody(req);
      bool bad = false;
      const auto slot = jsonInteger(body, "slotId", bad);
      if (bad || !slot || *slot < 1 || *slot > 1000000000) badQuery("slotId", "slotId must be a positive integer");
      return jsonResponse(200, ctx.bookings.reschedule(id, claims.userId, claims.role, static_cast<int>(*slot)));
    });
  });

  // Public tracking by reference code: status and timeline only, no personal data.
  CROW_ROUTE(app, "/bookings/track/<string>").methods("GET"_method)([&ctx](const crow::request&, const std::string& ref) {
    return guarded([&] { return jsonResponse(200, ctx.bookings.track(ref)); });
  });
}
