#pragma once
// Data access for the human-support chat. It uses the tables ChatSessions (one per escalated conversation),
// ChatMessages and SupportTickets (one per conversation: subject, assigned agent, notes, rating).
#include <optional>
#include <string>

#include <nanodbc/nanodbc.h>
#include <nlohmann/json.hpp>

namespace repo {

// One conversation with its ticket, the applicant's and the agent's names and the linked booking.
std::optional<nlohmann::json> supportSession(nanodbc::connection& conn, int sessionId, bool lockForUpdate);
int activeSupportSessionId(nanodbc::connection& conn, int userId, bool lockForUpdate);  // 0 when there is none
int createSupportSession(nanodbc::connection& conn, int userId, const std::string& language);
int createSupportTicket(nanodbc::connection& conn, int sessionId, int userId, int bookingId, const std::string& subject, const std::string& reason);
int addSupportMessage(nanodbc::connection& conn, int sessionId, const std::string& sender, const std::string& text, const std::string& provider);
nlohmann::json supportMessagesAfter(nanodbc::connection& conn, int sessionId, int afterId, int limit);
std::string lastSupportMessageSender(nanodbc::connection& conn, int sessionId);

bool claimSupportSession(nanodbc::connection& conn, int sessionId, int agentId);  // false if it was not waiting any more
void closeSupportSession(nanodbc::connection& conn, int sessionId, int rating, const std::string& comment);
void setSupportNotes(nanodbc::connection& conn, int sessionId, const std::string& notes);
int supportQueuePosition(nanodbc::connection& conn, int sessionId);  // 1 = next in line

// scope: waiting | mine | closed
nlohmann::json supportInbox(nanodbc::connection& conn, const std::string& scope, int agentId, bool isAdmin);

void setAgentOnline(nanodbc::connection& conn, int agentId, bool online);
bool isAgentOnline(nanodbc::connection& conn, int agentId);
void touchAgent(nanodbc::connection& conn, int agentId);  // "last seen" while the inbox is open
nlohmann::json supportStatus(nanodbc::connection& conn);  // { agentsOnline, waiting }

}  // namespace repo
