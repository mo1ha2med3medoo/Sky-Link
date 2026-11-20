#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "core/json_util.hpp"

void registerChatRoutes(App& app, AppContext& ctx) {
  // Which assistant services are ready (no secrets).
  CROW_ROUTE(app, "/chat/status").methods("GET"_method)([&ctx](const crow::request&) {
    return guarded([&] { return jsonResponse(200, ctx.chat.status()); });
  });

  // Asking the assistant works for visitors too (stricter limit, counted per IP address);
  // a valid token raises the limit. An invalid or expired token is simply treated as a visitor.
  CROW_ROUTE(app, "/chat").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      bool signedIn = false;
      std::string rateKey = "ip:" + req.remote_ip_address;
      if (!req.get_header_value("Authorization").empty()) {
        try {
          const jwt::Claims claims = requireAuth(req, ctx);
          signedIn = true;
          rateKey = "u:" + std::to_string(claims.userId);
        } catch (const ApiError&) {
        }
      }

      const nlohmann::json body = parseJsonBody(req);
      if (!body.contains("messages") || !body["messages"].is_array() || body["messages"].empty() || body["messages"].size() > 30)
        throw ApiError(400, "VALIDATION_ERROR", "messages must be a list of 1 to 30 messages");
      std::vector<ai::ChatMessage> messages;
      for (const auto& m : body["messages"]) {
        if (!m.is_object() || !m.contains("role") || !m["role"].is_string() || !m.contains("content") || !m["content"].is_string())
          throw ApiError(400, "VALIDATION_ERROR", "each message needs a role and a content");
        std::string content = m["content"].get<std::string>();
        if (content.size() > 4000) throw ApiError(400, "VALIDATION_ERROR", "a message is too long");
        messages.push_back({m["role"].get<std::string>(), content});
      }
      return jsonResponse(200, ctx.chat.reply(messages, jsonString(body, "language"), rateKey, signedIn));
    });
  });
}
