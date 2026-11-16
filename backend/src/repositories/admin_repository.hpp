#pragma once
// Data access for the admin panel. Lists come back as JSON (built by db::queryJson), writes return ids
// or whether a row was changed. Only integers and validated dates are ever placed into the SQL text;
// everything else is bound with ? or written with nlit() (see db/sql_text.hpp).
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nanodbc/nanodbc.h>
#include <nlohmann/json.hpp>

#include "models/models.hpp"

namespace repo {

// dashboard and exports
nlohmann::json adminStats(nanodbc::connection& conn);
std::vector<AdminBookingRow> adminBookingRows(nanodbc::connection& conn, int limit);
nlohmann::json paymentRowsForExport(nanodbc::connection& conn);
nlohmann::json uploadedDocuments(nanodbc::connection& conn, int bookingId);
bool setUploadedDocumentStatus(nanodbc::connection& conn, int documentId, const std::string& status);

// countries
nlohmann::json adminCountries(nanodbc::connection& conn);
int insertCountry(nanodbc::connection& conn, const std::string& code, const std::string& nameEn, const std::string& nameAr,
                  const std::string& region, bool active);
bool updateCountry(nanodbc::connection& conn, int id, const std::string& nameEn, const std::string& nameAr,
                   const std::string& region, bool active);
bool deleteCountry(nanodbc::connection& conn, int id);

// visas and their required documents
nlohmann::json adminVisas(nanodbc::connection& conn, int countryId, int visaTypeId);  // 0 = no filter
int insertVisa(nanodbc::connection& conn, int countryId, int visaTypeId, double fee, const std::string& currency,
               int processingDays, int validityDays, int maxStayDays, bool active);
bool updateVisa(nanodbc::connection& conn, int id, double fee, const std::string& currency, int processingDays,
                int validityDays, int maxStayDays, bool active);
bool deleteVisa(nanodbc::connection& conn, int id);
nlohmann::json visaDocuments(nanodbc::connection& conn, int visaId);
int insertDocument(nanodbc::connection& conn, int visaId, const std::string& nameEn, const std::string& nameAr, bool mandatory);
bool updateDocument(nanodbc::connection& conn, int id, const std::string& nameEn, const std::string& nameAr, bool mandatory);
bool deleteDocument(nanodbc::connection& conn, int id);

// centers, the visa types they serve, and the graph edges between them
nlohmann::json adminCenters(nanodbc::connection& conn);
nlohmann::json centerServices(nanodbc::connection& conn);  // [{centerId, visaTypeId}]
int insertCenter(nanodbc::connection& conn, const std::string& code, int cityId, const std::string& nameEn,
                 const std::string& nameAr, const std::string& address, double lat, double lon, const std::string& phone, bool active);
bool updateCenter(nanodbc::connection& conn, int id, int cityId, const std::string& nameEn, const std::string& nameAr,
                  const std::string& address, double lat, double lon, const std::string& phone, bool active);
bool deleteCenter(nanodbc::connection& conn, int id);
void replaceCenterServices(nanodbc::connection& conn, int centerId, const std::vector<int>& visaTypeIds);
nlohmann::json adminConnections(nanodbc::connection& conn);
int insertConnection(nanodbc::connection& conn, int fromId, int toId, int minutes);  // fromId < toId
bool updateConnection(nanodbc::connection& conn, int id, int minutes);
bool deleteConnection(nanodbc::connection& conn, int id);

// slots
nlohmann::json adminSlots(nanodbc::connection& conn, int centerId, int visaTypeId, const std::string& from, const std::string& to, int limit);
std::optional<nlohmann::json> adminSlotById(nanodbc::connection& conn, int id);
bool centerServesType(nanodbc::connection& conn, int centerId, int visaTypeId);
int insertSlotsIfMissing(nanodbc::connection& conn, int centerId, int visaTypeId, int capacity,
                         const std::vector<std::pair<std::string, std::string>>& dateTimes);  // returns rows created
bool updateSlotCapacity(nanodbc::connection& conn, int id, int capacity);
bool deleteEmptySlot(nanodbc::connection& conn, int id);

// users
nlohmann::json adminUsers(nanodbc::connection& conn);
int insertStaffUser(nanodbc::connection& conn, const NewUser& u, const std::string& role);
bool setUserActive(nanodbc::connection& conn, int id, bool active);

// audit log
void insertAudit(nanodbc::connection& conn, int userId, const std::string& action, const std::string& entityType,
                 const std::string& entityId, const std::string& details, const std::string& ip);
nlohmann::json auditLog(nanodbc::connection& conn, int limit);

}  // namespace repo
