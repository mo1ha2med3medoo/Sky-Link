#include "ai/providers.hpp"

#include <nlohmann/json.hpp>

namespace ai {
namespace {

using nlohmann::json;

json messagesJson(const std::vector<ChatMessage>& messages) {
  json arr = json::array();
  for (const ChatMessage& m : messages) {
    json one;
    one["role"] = m.role;
    one["content"] = m.content;
    arr.push_back(one);
  }
  return arr;
}

// A short, safe reason for the log: the provider's own error text (never our request).
std::string errorText(const std::string& body) {
  const json j = json::parse(body, nullptr, false);
  if (j.is_discarded() || !j.is_object()) return "";
  if (j.contains("error")) {
    const json& e = j["error"];
    if (e.is_object() && e.contains("message") && e["message"].is_string()) return truncateUtf8(e["message"].get<std::string>(), 120);
    if (e.is_string()) return truncateUtf8(e.get<std::string>(), 120);
  }
  return "";
}

ProviderResult failure(const HttpResponse& r) {
  ProviderResult out;
  out.httpStatus = r.status;
  if (r.status == 0) out.error = "network: " + r.error;
  else out.error = "HTTP " + std::to_string(r.status) + (errorText(r.body).empty() ? "" : ": " + errorText(r.body));
  return out;
}

}  // namespace

ProviderResult GroqProvider::complete(const std::vector<ChatMessage>& messages) {
  json body;
  body["model"] = model_;
  body["messages"] = messagesJson(messages);
  body["temperature"] = 0.3;
  body["max_completion_tokens"] = 600;
  body["stream"] = false;
  if (model_.rfind("openai/gpt-oss", 0) == 0) body["reasoning_effort"] = "low";  // answer fast: this is a help desk, not a puzzle
  const HttpResponse r = http_.postJson(base_ + "/chat/completions", {"Authorization: Bearer " + key_, "Content-Type: application/json"}, body.dump(), timeout_);
  if (r.status != 200) return failure(r);
  const json j = json::parse(r.body, nullptr, false);
  ProviderResult out;
  out.httpStatus = 200;
  if (j.is_discarded() || !j.contains("choices") || !j["choices"].is_array() || j["choices"].empty()) {
    out.error = "unexpected response";
    return out;
  }
  const json& msg = j["choices"][0]["message"];
  if (!msg.is_object() || !msg.contains("content") || !msg["content"].is_string()) {
    out.error = "no text in the response";
    return out;
  }
  out.ok = true;
  out.text = msg["content"].get<std::string>();
  return out;
}

ProviderResult OllamaProvider::complete(const std::vector<ChatMessage>& messages) {
  json body;
  body["model"] = model_;
  body["messages"] = messagesJson(messages);
  body["stream"] = false;
  body["options"] = {{"temperature", 0.3}, {"num_predict", 400}};
  const HttpResponse r = http_.postJson(base_ + "/api/chat", {"Content-Type: application/json"}, body.dump(), timeout_);
  if (r.status != 200) return failure(r);
  const json j = json::parse(r.body, nullptr, false);
  ProviderResult out;
  out.httpStatus = 200;
  if (j.is_discarded() || !j.contains("message") || !j["message"].is_object() || !j["message"].contains("content") || !j["message"]["content"].is_string()) {
    out.error = "unexpected response";
    return out;
  }
  out.ok = true;
  out.text = j["message"]["content"].get<std::string>();
  return out;
}

}  // namespace ai
