#pragma once
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ai/http_client.hpp"
#include "ai/policy.hpp"
#include "ai/provider_chain.hpp"
#include "core/config.hpp"
#include "core/rate_limiter.hpp"
#include "services/booking_service.hpp"
#include "services/catalog_service.hpp"

// The SkyLink assistant. For every question:
//   1. rate limit (per user, or per IP address for visitors)
//   2. a booking reference in the question is answered locally from the public tracking data (no AI)
//   3. personal data is removed from the conversation (e-mail, phone, passport, card, id, name)
//   4. real catalog facts (fees, times, centers) are added to the prompt
//   5. the AI providers are tried in order (Groq models, then Ollama)
//   6. if none answers, the offline FAQ answers
// Nothing the user typed and no key is ever logged.
class ChatService {
 public:
  ChatService(CatalogService& catalog, BookingService& bookings, const AiConfig& config, ai::HttpClient& http);

  // { reply, source: groq|ollama|tracking|handoff|faq, model?, redacted, language, suggestHuman }
  nlohmann::json reply(const std::vector<ai::ChatMessage>& messages, const std::string& languageHint, const std::string& rateKey, bool authenticated);

  // { enabled, providers: [...], fallback: "faq" } - which services are ready (no secrets)
  nlohmann::json status() const;

 private:
  static std::vector<std::shared_ptr<ai::ChatProvider>> buildProviders(const AiConfig& cfg, ai::HttpClient& http);
  // The offline answer; `matched` is false when it is only the generic "I could not find an answer" text.
  std::string answerFromFaq(const std::string& question, const std::string& lang, bool& matched) const;

  CatalogService& catalog_;
  BookingService& bookings_;
  AiConfig cfg_;
  ai::ProviderChain chain_;
  AttemptLimiter authLimiter_, anonLimiter_;
};
