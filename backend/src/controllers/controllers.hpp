#pragma once
#include "app_context.hpp"
#include "core/app.hpp"

void registerAuthRoutes(App& app, AppContext& ctx);
void registerCatalogRoutes(App& app, AppContext& ctx);
void registerAppointmentRoutes(App& app, AppContext& ctx);
void registerBookingRoutes(App& app, AppContext& ctx);
void registerPaymentRoutes(App& app, AppContext& ctx);
void registerNotificationRoutes(App& app, AppContext& ctx);
void registerAdminRoutes(App& app, AppContext& ctx);
void registerChatRoutes(App& app, AppContext& ctx);
void registerSupportRoutes(App& app, AppContext& ctx);
