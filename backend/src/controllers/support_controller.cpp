#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "core/json_util.hpp"

namespace {

std::vector<ai::ChatMessage> readTranscript(const nlohmann::json& body) {
  std::vector<ai::ChatMessage> out;
  if (!body.contains("transcript") || !body["transcript"].is_array()) return out;
  for (const auto& m : body["transcript"]) {
    if (!m.is_object() || !m.contains("role") || !m["role"].is_string() || !m.contains("content") || !m["content"].is_string()) continue;
    if (out.size() >= 30) break;
    out.push_back({m["role"].get<std::string>(), m["content"].get<std::string>()});
  }
  return out;
}

}  // namespace

void registerSupportRoutes(App& app, AppContext& ctx) {
  // How many agents are online and how many conversations are waiting (public: no personal data).
  CROW_ROUTE(app, "/support/status").methods("GET"_method)([&ctx](const crow::request&) {
    return guarded([&] { return jsonResponse(200, ctx.support.status()); });
  });

  // The applicant asks for a person. The recent chat with the assistant is copied in so the agent has the context.
  CROW_ROUTE(app, "/support/conversations").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      const nlohmann::json body = parseJsonBody(req);
      bool bad = false;
      const long long bookingId = jsonInteger(body, "bookingId", bad).value_or(0);
      if (bad || bookingId < 0 || bookingId > 2000000000) throw ApiError(400, "VALIDATION_ERROR", "bookingId must be a booking id");
      const nlohmann::json out = ctx.support.open(claims.userId, jsonString(body, "language"), readTranscript(body), jsonString(body, "message"), static_cast<int>(bookingId));
      return jsonResponse(out["created"].get<bool>() ? 201 : 200, out);
    });
  });

  CROW_ROUTE(app, "/support/conversations/current").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      return jsonResponse(200, ctx.support.current(claims.userId));
    });
  });

  // Polling: only the messages after `after` (the id of the last one the browser has).
  CROW_ROUTE(app, "/support/conversations/<int>/messages").methods("GET"_method, "POST"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.support.post(id, claims.userId, claims.role, jsonString(parseJsonBody(req), "content")));
      return jsonResponse(200, ctx.support.messages(id, claims.userId, claims.role, queryInt(req, "after", false, 0, 2000000000).value_or(0)));
    });
  });

  CROW_ROUTE(app, "/support/conversations/<int>/claim").methods("POST"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx, {"Agent", "Admin"});
      return jsonResponse(200, ctx.support.claim(id, claims.userId, claims.role));
    });
  });

  CROW_ROUTE(app, "/support/conversations/<int>/close").methods("POST"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      const nlohmann::json body = parseJsonBody(req);
      bool bad = false;
      const long long rating = jsonInteger(body, "rating", bad).value_or(0);
      if (bad) throw ApiError(400, "VALIDATION_ERROR", "rating must be a number from 1 to 5");
      return jsonResponse(200, ctx.support.close(id, claims.userId, claims.role, static_cast<int>(rating), jsonString(body, "comment")));
    });
  });

  CROW_ROUTE(app, "/support/conversations/<int>/notes").methods("PUT"_method)([&ctx](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx, {"Agent", "Admin"});
      return jsonResponse(200, ctx.support.setNotes(id, claims.userId, claims.role, jsonString(parseJsonBody(req), "notes")));
    });
  });

  // The agents' inbox. scope: waiting (oldest first), mine, closed.
  CROW_ROUTE(app, "/support/inbox").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx, {"Agent", "Admin"});
      const std::string scope = queryString(req, "scope");
      return jsonResponse(200, ctx.support.inbox(claims.userId, claims.role, scope.empty() ? "waiting" : scope));
    });
  });

  CROW_ROUTE(app, "/support/availability").methods("GET"_method, "PUT"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx, {"Agent", "Admin"});
      if (req.method == "PUT"_method) {
        const nlohmann::json body = parseJsonBody(req);
        bool bad = false;
        const auto online = jsonBool(body, "online", bad);
        if (bad || !online) throw ApiError(400, "VALIDATION_ERROR", "online must be true or false");
        return jsonResponse(200, ctx.support.setAvailability(claims.userId, *online));
      }
      return jsonResponse(200, ctx.support.availability(claims.userId));
    });
  });
}
