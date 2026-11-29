#include <mutex>

#include "algorithms/benchmark.hpp"
#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "core/json_util.hpp"
#include "core/validation.hpp"
#include "services/status_rules.hpp"

namespace {

AuditCtx auditOf(const jwt::Claims& admin, const crow::request& req) { return AuditCtx{admin.userId, req.remote_ip_address}; }

BookingQuery parseBookingQuery(const crow::request& req) {
  BookingQuery q;
  q.q = validation::trim(queryString(req, "q"));
  if (q.q.size() > 100) badQuery("q", "q is too long");
  q.status = queryString(req, "status");
  if (!q.status.empty() && !status::isKnown(q.status)) badQuery("status", "unknown status");
  const std::string sortBy = queryString(req, "sortBy");
  if (!sortBy.empty()) {
    if (!validSortKey(sortBy)) badQuery("sortBy", "sortBy must be createdAt, appointmentDate, status, fee, reference, applicant or country");
    q.sortBy = sortBy;
  }
  const std::string order = queryString(req, "order");
  if (!order.empty()) {
    if (order != "asc" && order != "desc") badQuery("order", "order must be asc or desc");
    q.order = order;
  }
  const std::string algorithm = queryString(req, "algorithm");
  if (!algorithm.empty()) {
    if (algorithm != "merge" && algorithm != "quick") badQuery("algorithm", "algorithm must be merge or quick");
    q.algorithm = algorithm;
  }
  return q;
}

crow::response csvResponse(const std::string& body, const std::string& filename) {
  crow::response r(200, body);
  r.set_header("Content-Type", "text/csv; charset=utf-8");
  r.set_header("Content-Disposition", "attachment; filename=\"" + filename + "\"");
  applySecurityHeaders(r);
  return r;
}

}  // namespace

void registerAdminRoutes(App& app, AppContext& ctx) {
  auto adminOf = [&ctx](const crow::request& req) { return requireAuth(req, ctx, {"Admin"}); };

  // ---------------------------------------------------------------- dashboard, exports, audit, benchmarks
  CROW_ROUTE(app, "/admin/stats").methods("GET"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      return jsonResponse(200, ctx.admin.stats());
    });
  });

  CROW_ROUTE(app, "/admin/audit").methods("GET"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      return jsonResponse(200, ctx.admin.auditEntries(queryInt(req, "limit", false, 1, 500).value_or(100)));
    });
  });

  CROW_ROUTE(app, "/admin/export/bookings.csv").methods("GET"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      return csvResponse(ctx.admin.bookingsCsv(parseBookingQuery(req)), "bookings.csv");
    });
  });

  CROW_ROUTE(app, "/admin/export/payments.csv").methods("GET"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      return csvResponse(ctx.admin.paymentsCsv(), "payments.csv");
    });
  });

  // Runs the project's algorithms on growing inputs and returns the timings (the front-end charts them).
  // ?quick=false runs the full sizes (up to 100,000 elements): use a Release build for meaningful numbers.
  CROW_ROUTE(app, "/admin/benchmarks").methods("GET"_method)([adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      static std::mutex benchMutex;
      std::unique_lock<std::mutex> lock(benchMutex, std::try_to_lock);
      if (!lock.owns_lock()) throw ApiError(409, "BUSY", "A benchmark is already running");
      crow::response r(200, algo::bench::runBenchmarksJson(queryString(req, "quick") != "false"));
      r.set_header("Content-Type", "application/json; charset=utf-8");
      applySecurityHeaders(r);
      return r;
    });
  });

  // Runs the appointment-reminder job right now; `hours` widens the window (handy for a demo).
  CROW_ROUTE(app, "/admin/reminders/run").methods("POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      const int hours = queryInt(req, "hours", false, 1, 720).value_or(24);
      nlohmann::json j;
      j["created"] = ctx.reminders.runOnce(hours);
      j["windowHours"] = hours;
      return jsonResponse(200, j);
    });
  });

  // ---------------------------------------------------------------- applications
  CROW_ROUTE(app, "/admin/bookings").methods("GET"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      const int limit = queryInt(req, "limit", false, 1, 1000).value_or(200);
      const int offset = queryInt(req, "offset", false, 0, 100000).value_or(0);
      return jsonResponse(200, ctx.admin.bookings(parseBookingQuery(req), limit, offset));
    });
  });

  CROW_ROUTE(app, "/admin/bookings/<int>").methods("GET"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      return jsonResponse(200, ctx.admin.bookingDetail(id, admin.userId));
    });
  });

  // Moves a booking to another status. The workflow rules decide what is allowed (409 INVALID_TRANSITION).
  // The applicant gets a notification and a simulated e-mail with the optional note.
  CROW_ROUTE(app, "/admin/bookings/<int>/status").methods("POST"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      const nlohmann::json body = parseJsonBody(req);
      const std::string to = jsonString(body, "status");
      const std::string note = validation::trim(jsonString(body, "note"));
      if (to.empty()) badQuery("status", "status is required");
      if (note.size() > 500) badQuery("note", "note is too long (max 500 characters)");
      return jsonResponse(200, ctx.admin.changeBookingStatus(id, to, note, auditOf(admin, req)));
    });
  });

  CROW_ROUTE(app, "/admin/uploaded-documents/<int>/review").methods("POST"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      return jsonResponse(200, ctx.admin.reviewDocument(id, jsonString(parseJsonBody(req), "status"), auditOf(admin, req)));
    });
  });

  // ---------------------------------------------------------------- countries
  CROW_ROUTE(app, "/admin/countries").methods("GET"_method, "POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.admin.createCountry(parseJsonBody(req), auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.countries());
    });
  });

  CROW_ROUTE(app, "/admin/countries/<int>").methods("PUT"_method, "DELETE"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "DELETE"_method) return jsonResponse(200, ctx.admin.deleteCountry(id, auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.updateCountry(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  // ---------------------------------------------------------------- visas and their documents
  CROW_ROUTE(app, "/admin/visas").methods("GET"_method, "POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.admin.createVisa(parseJsonBody(req), auditOf(admin, req)));
      const int countryId = queryInt(req, "countryId", false).value_or(0);
      const int typeId = queryInt(req, "visaTypeId", false).value_or(0);
      return jsonResponse(200, ctx.admin.visas(countryId, typeId));
    });
  });

  CROW_ROUTE(app, "/admin/visas/<int>").methods("PUT"_method, "DELETE"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "DELETE"_method) return jsonResponse(200, ctx.admin.deleteVisa(id, auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.updateVisa(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  CROW_ROUTE(app, "/admin/visas/<int>/documents").methods("GET"_method, "POST"_method)([&ctx, adminOf](const crow::request& req, int visaId) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.admin.createDocument(visaId, parseJsonBody(req), auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.documents(visaId));
    });
  });

  CROW_ROUTE(app, "/admin/documents/<int>").methods("PUT"_method, "DELETE"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "DELETE"_method) return jsonResponse(200, ctx.admin.deleteDocument(id, auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.updateDocument(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  // ---------------------------------------------------------------- centers and the graph
  CROW_ROUTE(app, "/admin/centers").methods("GET"_method, "POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.admin.createCenter(parseJsonBody(req), auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.centers());
    });
  });

  CROW_ROUTE(app, "/admin/centers/<int>").methods("PUT"_method, "DELETE"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "DELETE"_method) return jsonResponse(200, ctx.admin.deleteCenter(id, auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.updateCenter(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  CROW_ROUTE(app, "/admin/centers/<int>/services").methods("PUT"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      return jsonResponse(200, ctx.admin.setCenterServices(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  CROW_ROUTE(app, "/admin/connections").methods("GET"_method, "POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.admin.createConnection(parseJsonBody(req), auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.connections());
    });
  });

  CROW_ROUTE(app, "/admin/connections/<int>").methods("PUT"_method, "DELETE"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "DELETE"_method) return jsonResponse(200, ctx.admin.deleteConnection(id, auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.updateConnection(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  // ---------------------------------------------------------------- slots
  CROW_ROUTE(app, "/admin/slots").methods("GET"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      adminOf(req);
      const int centerId = queryInt(req, "centerId", false).value_or(0);
      const int typeId = queryInt(req, "visaTypeId", false).value_or(0);
      const int limit = queryInt(req, "limit", false, 1, 1000).value_or(300);
      return jsonResponse(200, ctx.admin.slots(centerId, typeId, queryString(req, "from"), queryString(req, "to"), limit));
    });
  });

  CROW_ROUTE(app, "/admin/slots/bulk").methods("POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      return jsonResponse(201, ctx.admin.createSlots(parseJsonBody(req), auditOf(admin, req)));
    });
  });

  CROW_ROUTE(app, "/admin/slots/<int>").methods("PUT"_method, "DELETE"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "DELETE"_method) return jsonResponse(200, ctx.admin.deleteSlot(id, auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.updateSlot(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });

  // ---------------------------------------------------------------- users and support agents
  CROW_ROUTE(app, "/admin/users").methods("GET"_method, "POST"_method)([&ctx, adminOf](const crow::request& req) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      if (req.method == "POST"_method) return jsonResponse(201, ctx.admin.createAgent(parseJsonBody(req), auditOf(admin, req)));
      return jsonResponse(200, ctx.admin.users());
    });
  });

  CROW_ROUTE(app, "/admin/users/<int>").methods("PUT"_method)([&ctx, adminOf](const crow::request& req, int id) {
    return guarded([&] {
      const jwt::Claims admin = adminOf(req);
      return jsonResponse(200, ctx.admin.setUserActive(id, parseJsonBody(req), auditOf(admin, req)));
    });
  });
}
