#pragma once
// Data access: plain SQL against SQL Server. Every function takes the connection to use, so a service
// decides whether several calls share one transaction. Parameterized queries only (values are bound
// with ?); Unicode text and validated dates are the only things placed in the SQL text (see sql_text.hpp).
#include <optional>
#include <string>
#include <vector>

#include <nanodbc/nanodbc.h>

#include "models/models.hpp"

namespace repo {

struct DbNow {
  std::string date, time;  // database server local time: "YYYY-MM-DD", "HH:MM:SS"
};
DbNow now(nanodbc::connection& conn);

// users
std::optional<User> userByEmail(nanodbc::connection& conn, const std::string& email);
std::optional<User> userById(nanodbc::connection& conn, int id);
int insertUser(nanodbc::connection& conn, const NewUser& u);
bool cityExists(nanodbc::connection& conn, int cityId);

// catalog
std::vector<Country> countries(nanodbc::connection& conn);
std::vector<VisaType> visaTypes(nanodbc::connection& conn);
std::vector<City> cities(nanodbc::connection& conn);
std::vector<Center> centers(nanodbc::connection& conn);
std::vector<ConnectionRow> connections(nanodbc::connection& conn);
std::vector<VisaRow> visas(nanodbc::connection& conn, const VisaFilter& filter);
std::optional<VisaRow> visaById(nanodbc::connection& conn, int id);
std::vector<RequiredDoc> requiredDocs(nanodbc::connection& conn, int visaId);

// slots
// Free slots (booked < capacity) for a visa type, sorted by center, date, time.
std::vector<SlotRow> freeSlotsForType(nanodbc::connection& conn, int visaTypeId);
// Next free slots at one center that are still in the future.
std::vector<SlotRow> upcomingFreeSlots(nanodbc::connection& conn, int centerId, int visaTypeId, int limit);
// Locks the slot row (UPDLOCK, HOLDLOCK). Call inside a transaction.
std::optional<SlotLock> lockSlot(nanodbc::connection& conn, int slotId);
// booked += delta, guarded so it never leaves 0..capacity. Throws if the guard fails.
void adjustBooked(nanodbc::connection& conn, int slotId, int delta);
// booked -= 1 but never below 0 (used when a booking is cancelled or moved).
void releaseSlot(nanodbc::connection& conn, int slotId);

// bookings
std::vector<BookingRow> bookingsForUser(nanodbc::connection& conn, int userId);
std::optional<BookingRow> bookingById(nanodbc::connection& conn, int id);
std::optional<BookingRow> bookingByReference(nanodbc::connection& conn, const std::string& reference);
std::optional<ApplicantRow> applicantFor(nanodbc::connection& conn, int bookingId);
std::vector<TimelineEntry> timelineFor(nanodbc::connection& conn, int bookingId);
bool referenceExists(nanodbc::connection& conn, const std::string& reference);
int insertBooking(nanodbc::connection& conn, const NewBooking& b);
void insertApplicant(nanodbc::connection& conn, int bookingId, const ApplicantRow& a);
void insertHistory(nanodbc::connection& conn, int bookingId, const std::string& oldStatus,
                   const std::string& newStatus, const std::string& note, int changedBy);
std::optional<BookingLock> lockBooking(nanodbc::connection& conn, int bookingId);
void updateBookingStatus(nanodbc::connection& conn, int bookingId, const std::string& status);
void updateBookingSlot(nanodbc::connection& conn, int bookingId, int slotId);

// payments (card numbers are never stored - only the last four digits)
int insertPayment(nanodbc::connection& conn, const NewPayment& p);
std::vector<PaymentRow> paymentsForBooking(nanodbc::connection& conn, int bookingId);  // newest first

// notifications and the simulated e-mail outbox
void insertNotification(nanodbc::connection& conn, int userId, const std::string& category, const std::string& event,
                        const std::string& paramsJson, int bookingId);
std::vector<NotificationRow> notificationsFor(nanodbc::connection& conn, int userId, int limit, bool unreadOnly);
int unreadCount(nanodbc::connection& conn, int userId);
bool markNotificationRead(nanodbc::connection& conn, int notificationId, int userId);
int markAllNotificationsRead(nanodbc::connection& conn, int userId);
void insertEmail(nanodbc::connection& conn, const std::string& to, const std::string& subject, const std::string& body);

// bookings whose appointment starts within the next `hours` and that have no reminder for that slot yet
std::vector<ReminderRow> dueReminders(nanodbc::connection& conn, int hours);

}  // namespace repo
