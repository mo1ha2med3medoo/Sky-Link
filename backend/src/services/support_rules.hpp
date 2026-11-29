#pragma once
// The rules of the human-support chat, as pure functions (no database): who may read, write, claim and close
// a conversation, how messages are cleaned, and how system events are stored. Pure code.
#include <string>
#include <utility>

#include "algorithms/text.hpp"
#include "ai/policy.hpp"

namespace support {

constexpr std::size_t kMaxMessageChars = 1000;

struct SessionView {
  int id = 0;
  int userId = 0;          // the applicant
  int assignedAgentId = 0; // 0 while nobody has claimed it
  std::string status;      // Escalated (waiting) | HumanActive | Closed
};

inline bool isStaff(const std::string& role) { return role == "Agent" || role == "Admin"; }

// An applicant reads their own chat; an agent reads the waiting chats (to decide) and the ones assigned to them; an admin reads all.
inline bool canRead(const std::string& role, int actorId, const SessionView& s) {
  if (role == "Admin") return true;
  if (role == "Agent") return s.status == "Escalated" || s.assignedAgentId == actorId;
  return s.userId == actorId;
}

// Writing needs an open chat: the applicant who owns it, or the agent who claimed it.
inline bool canPost(const std::string& role, int actorId, const SessionView& s) {
  if (s.status == "Closed") return false;
  if (isStaff(role)) return s.status == "HumanActive" && s.assignedAgentId == actorId;
  return role == "User" && s.userId == actorId;
}

inline bool canClaim(const std::string& role, const SessionView& s) { return isStaff(role) && s.status == "Escalated"; }

inline bool canClose(const std::string& role, int actorId, const SessionView& s) {
  if (s.status == "Closed") return false;
  if (role == "Admin") return true;
  if (role == "Agent") return s.assignedAgentId == actorId;
  return role == "User" && s.userId == actorId;
}

// Trims, drops control characters (keeps new lines) and checks the length. Returns "" and sets `error` when not valid.
inline std::string cleanMessage(const std::string& raw, std::string& error) {
  std::string out;
  int newlines = 0;
  for (char c : raw) {
    if (c == '\r') continue;
    if (c == '\n') {
      if (++newlines > 2) continue;
    } else {
      if (static_cast<unsigned char>(c) < 0x20 && c != '\t') continue;
      newlines = 0;
    }
    out.push_back(c);
  }
  std::size_t b = 0, e = out.size();
  while (b < e && (out[b] == ' ' || out[b] == '\n' || out[b] == '\t')) ++b;
  while (e > b && (out[e - 1] == ' ' || out[e - 1] == '\n' || out[e - 1] == '\t')) --e;
  out = out.substr(b, e - b);
  if (out.empty()) {
    error = "The message is empty";
    return "";
  }
  if (algo::text::decodeUtf8(out).size() > kMaxMessageChars) {
    error = "The message is too long (max " + std::to_string(kMaxMessageChars) + " characters)";
    return "";
  }
  return out;
}

// One line for the inbox list.
inline std::string preview(const std::string& text, std::size_t maxChars = 80) {
  std::string flat;
  bool space = false;
  for (char c : text) {
    if (c == '\n' || c == '\t' || c == ' ') {
      space = true;
    } else {
      if (space && !flat.empty()) flat.push_back(' ');
      space = false;
      flat.push_back(c);
    }
  }
  const std::string cut = ai::truncateUtf8(flat, maxChars);
  return cut.size() < flat.size() ? cut + "…" : cut;
}

// System lines ("an agent joined") are stored as "event" or "event|argument" and translated by the front-end.
inline std::string encodeSystem(const std::string& event, const std::string& arg = "") { return arg.empty() ? event : event + "|" + arg; }
inline std::pair<std::string, std::string> decodeSystem(const std::string& stored) {
  const std::size_t bar = stored.find('|');
  return bar == std::string::npos ? std::make_pair(stored, std::string()) : std::make_pair(stored.substr(0, bar), stored.substr(bar + 1));
}

inline bool validRating(int r) { return r >= 1 && r <= 5; }

}  // namespace support
