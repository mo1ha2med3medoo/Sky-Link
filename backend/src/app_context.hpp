#pragma once
// Everything the controllers need, created once in main().
#include "ai/http_client.hpp"
#include "core/config.hpp"
#include "db/pool.hpp"
#include "services/admin_service.hpp"
#include "services/appointment_service.hpp"
#include "services/auth_service.hpp"
#include "services/booking_service.hpp"
#include "services/catalog_service.hpp"
#include "services/chat_service.hpp"
#include "services/support_service.hpp"
#include "services/notification_service.hpp"
#include "services/payment_service.hpp"
#include "services/reminder_job.hpp"

struct AppContext {
  AppConfig config;
  db::ConnectionPool pool;
  CatalogService catalog;
  AppointmentService appointments;
  BookingService bookings;
  AdminService admin;
  NotificationService notifications;
  PaymentService payments;
  ReminderJob reminders;
  AuthService auth;
  ai::CurlHttpClient http;
  ChatService chat;
  SupportService support;

  explicit AppContext(AppConfig cfg)
      : config(std::move(cfg)),
        pool(config.dbConnectionString, static_cast<std::size_t>(config.dbPoolSize)),
        catalog(pool),
        appointments(pool, catalog),
        bookings(pool),
        admin(pool, bookings, catalog, appointments),
        notifications(pool),
        payments(pool, bookings),
        reminders(pool),
        auth(pool, config.jwtSecret, config.tokenTtlSeconds, config.loginMaxFailures, config.loginWindowSeconds),
        chat(catalog, bookings, config.ai, http),
        support(pool) {}
};
