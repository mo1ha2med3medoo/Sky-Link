#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "models/json_io.hpp"

namespace {
nlohmann::json authBody(const AuthResult& r, const AuthService& auth) {
  nlohmann::json j;
  j["user"] = jsonio::userJson(r.user);
  j["token"] = r.token;
  j["tokenType"] = "Bearer";
  j["expiresInSeconds"] = auth.tokenTtlSeconds();
  return j;
}
}  // namespace

void registerAuthRoutes(App& app, AppContext& ctx) {
  CROW_ROUTE(app, "/auth/register").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const AuthResult r = ctx.auth.registerUser(parseJsonBody(req), req.remote_ip_address);
      return jsonResponse(201, authBody(r, ctx.auth));
    });
  });

  CROW_ROUTE(app, "/auth/login").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const AuthResult r = ctx.auth.login(parseJsonBody(req), req.remote_ip_address);
      return jsonResponse(200, authBody(r, ctx.auth));
    });
  });

  CROW_ROUTE(app, "/auth/me").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      nlohmann::json j;
      j["user"] = jsonio::userJson(ctx.auth.me(claims.userId));
      return jsonResponse(200, j);
    });
  });
}
