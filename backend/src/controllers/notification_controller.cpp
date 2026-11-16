#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"

void registerNotificationRoutes(App& app, AppContext& ctx) {
  CROW_ROUTE(app, "/notifications").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      const int limit = queryInt(req, "limit", false, 1, 200).value_or(50);
      const bool unreadOnly = queryString(req, "unread") == "true";
      return jsonResponse(200, ctx.notifications.list(claims.userId, limit, unreadOnly));
    });
  });

  CROW_ROUTE(app, "/notifications/unread-count").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      nlohmann::json j;
      j["unread"] = ctx.notifications.unread(claims.userId);
      return jsonResponse(200, j);
    });
  });

  CROW_ROUTE(app, "/notifications/read-all").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      nlohmann::json j;
      j["marked"] = ctx.notifications.markAllRead(claims.userId);
      j["unread"] = 0;
      return jsonResponse(200, j);
    });
  });

  CROW_ROUTE(app, "/notifications/<int>/read").methods("POST"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      return jsonResponse(200, ctx.notifications.markRead(id, claims.userId));
    });
  });
}
