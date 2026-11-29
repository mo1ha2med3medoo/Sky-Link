#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

#include "app_context.hpp"
#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "core/app.hpp"
#include "core/config.hpp"
#include "core/errors.hpp"
#include "core/logger.hpp"
#include "db/database.hpp"

int main(int argc, char** argv) {
  // Print the reason instead of showing the Windows "abort() has been called" dialog.
  std::set_terminate([] {
    try {
      if (auto e = std::current_exception()) std::rethrow_exception(e);
    } catch (const std::exception& ex) {
      logx::error(std::string("FATAL uncaught exception: ") + ex.what());
    } catch (...) {
      logx::error("FATAL unknown exception");
    }
    std::_Exit(3);
  });

  AppConfig cfg;
  try {
    cfg = loadConfig(envOr("CONFIG_PATH", "config/app.config.json"));
  } catch (const std::exception& e) {
    logx::error(e.what());
    return 1;
  }

  // Diagnostic mode: test only the database connection, no web server.
  if (argc > 1 && std::string(argv[1]) == "--dbtest") {
    logx::info("DB test starting...");
    auto r = db::checkConnection(cfg.dbConnectionString);
    logx::info(std::string("DB test ") + (r.ok ? "OK: " : "FAILED: ") + r.message);
    return r.ok ? 0 : 2;
  }

  AppContext ctx(cfg);
  try {  // warm the caches; if the database is down the first request retries
    ctx.catalog.reload();
    ctx.appointments.reloadGraph();
    logx::info("Catalog and centers graph loaded");
  } catch (const std::exception& e) {
    logx::warn(std::string("Start-up load failed (will retry on first request): ") + e.what());
  }

  App app;
  app.loglevel(crow::LogLevel::Warning);
  auto& cors = app.get_middleware<crow::CORSHandler>();
  cors.global()
      .origin(cfg.corsOrigin)
      .headers("Content-Type", "Authorization")
      .methods("GET"_method, "POST"_method, "PUT"_method, "PATCH"_method, "DELETE"_method);

  CROW_ROUTE(app, "/health")
  ([&cfg]() {
    return guarded([&] {
      logx::info("/health: checking database...");
      auto check = db::checkConnection(cfg.dbConnectionString);
      nlohmann::json body = {{"status", check.ok ? "ok" : "degraded"},
                             {"service", "visa-booking-api"},
                             {"database", {{"connected", check.ok}, {"message", check.message}}}};
      return jsonResponse(check.ok ? 200 : 503, body);
    });
  });

  registerAuthRoutes(app, ctx);
  registerCatalogRoutes(app, ctx);
  registerAppointmentRoutes(app, ctx);
  registerBookingRoutes(app, ctx);
  registerPaymentRoutes(app, ctx);
  registerNotificationRoutes(app, ctx);
  registerAdminRoutes(app, ctx);
  registerChatRoutes(app, ctx);
  registerSupportRoutes(app, ctx);

  // Unknown routes return the same JSON error shape.
  CROW_CATCHALL_ROUTE(app)
  ([](const crow::request&) { return jsonError(404, "NOT_FOUND", "Route not found"); });

  {
    const nlohmann::json aiStatus = ctx.chat.status();
    std::string providers;
    for (const auto& p : aiStatus["providers"]) providers += std::string(providers.empty() ? "" : ", ") + p.get<std::string>();
    logx::info("AI assistant: " + (providers.empty() ? std::string("no AI provider configured") : "providers = " + providers) + " (the offline FAQ is always available)");
    if (cfg.ai.enabled && cfg.ai.groqApiKey.empty()) logx::warn("GROQ_API_KEY is not set: the assistant will use Ollama (if running) or the offline FAQ");
  }
  ctx.reminders.start(cfg.reminderIntervalSeconds, cfg.reminderWindowHours);
  logx::info("Visa Booking API starting on http://localhost:" + std::to_string(cfg.port));
  try {
    app.port(static_cast<uint16_t>(cfg.port)).multithreaded().run();
  } catch (const std::exception& e) {
    logx::error(std::string("Server stopped: ") + e.what());
    ctx.reminders.stop();
    return 1;
  }
  ctx.reminders.stop();
  return 0;
}
