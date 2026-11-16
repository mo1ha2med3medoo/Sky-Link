#pragma once
#include <string>

#include <nlohmann/json.hpp>

#include "db/pool.hpp"
#include "services/admin_bookings.hpp"
#include "services/appointment_service.hpp"
#include "services/booking_service.hpp"
#include "services/catalog_service.hpp"

// Who is making a change (written to the audit log with every admin write).
struct AuditCtx {
  int adminId = 0;
  std::string ip;
};

// Everything the admin panel can do. Every write runs in one transaction together with its audit-log
// row, so a change is either fully saved (and logged) or not saved at all. Callers must be admins
// (the controller checks the token).
class AdminService {
 public:
  AdminService(db::ConnectionPool& pool, BookingService& bookings, CatalogService& catalog, AppointmentService& appointments)
      : pool_(pool), bookings_(bookings), catalog_(catalog), appointments_(appointments) {}

  nlohmann::json stats();

  // applications
  nlohmann::json bookings(const BookingQuery& query, int limit, int offset);  // { total, items }
  std::string bookingsCsv(const BookingQuery& query);
  std::string paymentsCsv();
  nlohmann::json bookingDetail(int bookingId, int adminId);
  nlohmann::json changeBookingStatus(int bookingId, const std::string& to, const std::string& note, const AuditCtx& ac);
  nlohmann::json reviewDocument(int documentId, const std::string& status, const AuditCtx& ac);

  // countries
  nlohmann::json countries();
  nlohmann::json createCountry(const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json updateCountry(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json deleteCountry(int id, const AuditCtx& ac);

  // visas and required documents
  nlohmann::json visas(int countryId, int visaTypeId);
  nlohmann::json createVisa(const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json updateVisa(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json deleteVisa(int id, const AuditCtx& ac);
  nlohmann::json documents(int visaId);
  nlohmann::json createDocument(int visaId, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json updateDocument(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json deleteDocument(int id, const AuditCtx& ac);

  // centers and the graph
  nlohmann::json centers();  // each center has "visaTypeIds"
  nlohmann::json createCenter(const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json updateCenter(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json deleteCenter(int id, const AuditCtx& ac);
  nlohmann::json setCenterServices(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json connections();  // { connections, unreachable }
  nlohmann::json createConnection(const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json updateConnection(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json deleteConnection(int id, const AuditCtx& ac);

  // slots
  nlohmann::json slots(int centerId, int visaTypeId, const std::string& from, const std::string& to, int limit);
  nlohmann::json createSlots(const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json updateSlot(int id, const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json deleteSlot(int id, const AuditCtx& ac);

  // users and agents
  nlohmann::json users();
  nlohmann::json createAgent(const nlohmann::json& body, const AuditCtx& ac);
  nlohmann::json setUserActive(int id, const nlohmann::json& body, const AuditCtx& ac);

  nlohmann::json auditEntries(int limit);

 private:
  template <class F>
  nlohmann::json tx(F&& work);
  void refreshCaches();  // after changes to countries, centers or the graph

  db::ConnectionPool& pool_;
  BookingService& bookings_;
  CatalogService& catalog_;
  AppointmentService& appointments_;
};
