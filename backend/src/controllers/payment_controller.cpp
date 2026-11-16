#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"

void registerPaymentRoutes(App& app, AppContext& ctx) {
  // Simulated card payment. The request body (which contains card data) is never logged or stored.
  CROW_ROUTE(app, "/payments/simulate").methods("POST"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      const PayInput input = ctx.payments.parse(parseJsonBody(req));
      return jsonResponse(200, ctx.payments.pay(claims.userId, input));
    });
  });

  // The booking and all its payment attempts (newest first): used by the receipt page.
  CROW_ROUTE(app, "/payments/<int>").methods("GET"_method)([&ctx](const crow::request& req, int bookingId) {
    return guarded([&] {
      const jwt::Claims claims = requireAuth(req, ctx);
      return jsonResponse(200, ctx.payments.forBooking(bookingId, claims.userId, claims.role));
    });
  });
}
