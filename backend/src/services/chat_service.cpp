#include "services/chat_service.hpp"

#include "ai/faq.hpp"
#include "ai/grounding.hpp"
#include "ai/providers.hpp"
#include "ai/redactor.hpp"
#include "core/api_error.hpp"
#include "core/logger.hpp"

namespace {

ai::GroundingData groundingFrom(CatalogService& catalog) {
  const std::shared_ptr<const CatalogSnapshot> snap = catalog.snapshot();
  ai::GroundingData d;
  d.countries = snap->countries;
  d.types = snap->visaTypes;
  d.cities = snap->cities;
  d.centers = snap->centers;
  CatalogService* service = &catalog;
  d.visasOf = [service](int countryId) {
    VisaSearch search;
    search.country = std::to_string(countryId);
    return service->searchVisas(search);
  };
  return d;
}

}  // namespace

std::vector<std::shared_ptr<ai::ChatProvider>> ChatService::buildProviders(const AiConfig& cfg, ai::HttpClient& http) {
  std::vector<std::shared_ptr<ai::ChatProvider>> list;
  if (!cfg.enabled) return list;
  for (const std::string& model : cfg.groqModels)
    list.push_back(std::make_shared<ai::GroqProvider>(http, cfg.groqApiKey, model, cfg.groqBaseUrl, cfg.groqTimeoutSeconds));
  list.push_back(std::make_shared<ai::OllamaProvider>(http, cfg.ollamaUrl, cfg.ollamaModel, cfg.ollamaTimeoutSeconds));
  return list;
}

ChatService::ChatService(CatalogService& catalog, BookingService& bookings, const AiConfig& config, ai::HttpClient& http)
    : catalog_(catalog),
      bookings_(bookings),
      cfg_(config),
      chain_(buildProviders(config, http)),
      authLimiter_(config.rateMax, config.rateWindowSeconds),
      anonLimiter_(config.rateMaxAnonymous, config.rateWindowSeconds) {}

nlohmann::json ChatService::status() const {
  nlohmann::json j;
  j["enabled"] = cfg_.enabled;
  nlohmann::json providers = nlohmann::json::array();
  for (const std::string& p : chain_.configuredProviders()) providers.push_back(p);
  j["providers"] = providers;
  j["fallback"] = "faq";
  return j;
}

std::string ChatService::answerFromFaq(const std::string& question, const std::string& lang, bool& matched) const {
  const auto hit = ai::matchFaq(question, lang);
  matched = hit.has_value();
  return hit ? hit->answer : ai::faqFallback(lang);
}

nlohmann::json ChatService::reply(const std::vector<ai::ChatMessage>& messages, const std::string& languageHint, const std::string& rateKey, bool authenticated) {
  if (messages.empty() || messages.back().role != "user" || algo::text::normalize(messages.back().content).empty())
    throw ApiError(400, "VALIDATION_ERROR", "The last message must be a question from the user");

  AttemptLimiter& limiter = authenticated ? authLimiter_ : anonLimiter_;
  if (limiter.blocked(rateKey)) throw ApiError(429, "RATE_LIMITED", "Too many messages. Please wait a little before asking again.", nullptr, limiter.retryAfterSeconds(rateKey));
  limiter.record(rateKey);

  const std::string original = ai::truncateUtf8(messages.back().content, static_cast<std::size_t>(cfg_.maxMessageChars));
  const std::string lang = ai::detectLanguage(original, languageHint);
  nlohmann::json out;
  out["language"] = lang;
  out["suggestHuman"] = false;

  // A booking reference is answered here from the public tracking data: it never goes to an AI service.
  const std::vector<std::string> refs = ai::extractBookingRefs(original);
  if (!refs.empty()) {
    std::string text;
    try {
      const nlohmann::json t = bookings_.track(refs[0]);
      text = ai::trackingReply(t["reference"].get<std::string>(), t["status"].get<std::string>(), t["appointment"]["date"].get<std::string>(),
                               t["appointment"]["time"].get<std::string>(), lang);
    } catch (const ApiError& e) {
      if (e.status() != 404) throw;
      text = lang == "ar" ? "ماقدرتش ألاقي حجز بالرقم ده. راجع الرقم (شكله VB-XXXXXXXX) وحاول تاني."
                          : "I could not find a booking with that reference. Please check it (it looks like VB-XXXXXXXX) and try again.";
    }
    out["reply"] = text;
    out["source"] = "tracking";
    out["redacted"] = 0;
    return out;
  }

  // The user asked for a person: no AI is needed, the chat window shows the "Talk to a human" button.
  if (ai::wantsHuman(original)) {
    out["reply"] = lang == "ar" ? "أكيد، أقدر أوصلك بموظف دعم. اضغط «كلّم موظف» تحت واكتب له اللي محتاجه."
                                : "Sure, I can connect you with a support agent. Press \"Talk to a human\" below and tell them what you need.";
    out["source"] = "handoff";
    out["redacted"] = 0;
    out["suggestHuman"] = true;
    return out;
  }

  // Remove personal data from everything that could leave this server.
  std::vector<ai::ChatMessage> history = ai::trimHistory(messages, static_cast<std::size_t>(cfg_.maxHistory), static_cast<std::size_t>(cfg_.maxMessageChars));
  int redactedInQuestion = 0;
  for (std::size_t i = 0; i < history.size(); ++i) {
    const ai::Redaction r = ai::redact(history[i].content);
    history[i].content = r.text;
    if (i + 1 == history.size()) redactedInQuestion = r.replaced;
  }
  out["redacted"] = redactedInQuestion;
  const std::string question = history.empty() ? std::string() : history.back().content;

  const std::string facts = ai::buildFacts(question, groundingFrom(catalog_));
  std::vector<ai::ChatMessage> prompt;
  prompt.push_back({"system", ai::buildSystemPrompt(lang, facts)});
  prompt.insert(prompt.end(), history.begin(), history.end());

  const ai::ChainResult result = chain_.run(prompt);
  for (const ai::ChainAttempt& a : result.attempts)
    if (a.outcome == "failed") logx::warn("chat: " + a.provider + " (" + a.model + ") failed, status " + std::to_string(a.httpStatus));
  if (result.ok) {
    out["reply"] = ai::sanitizeReply(result.text);
    out["source"] = result.provider;
    out["model"] = result.model;
  } else {
    bool matched = false;
    out["reply"] = answerFromFaq(question, lang, matched);
    out["source"] = "faq";
    out["suggestHuman"] = !matched;  // nothing found: offer a person
  }
  return out;
}
