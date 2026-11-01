#pragma once
// Everything the controllers need, created once in main().
#include "core/config.hpp"
#include "db/pool.hpp"
#include "services/appointment_service.hpp"
#include "services/auth_service.hpp"
#include "services/booking_service.hpp"
#include "services/catalog_service.hpp"

struct AppContext {
  AppConfig config;
  db::ConnectionPool pool;
  CatalogService catalog;
  AppointmentService appointments;
  BookingService bookings;
  AuthService auth;

  explicit AppContext(AppConfig cfg)
      : config(std::move(cfg)),
        pool(config.dbConnectionString, static_cast<std::size_t>(config.dbPoolSize)),
        catalog(pool),
        appointments(pool, catalog),
        bookings(pool),
        auth(pool, config.jwtSecret, config.tokenTtlSeconds, config.loginMaxFailures, config.loginWindowSeconds) {}
};
