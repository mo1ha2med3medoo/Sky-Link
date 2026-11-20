#pragma once
#include <string>

#include "ai/http_client.hpp"
#include "ai/provider_chain.hpp"

namespace ai {

// Groq's OpenAI-compatible chat endpoint (free tier). One object per model.
class GroqProvider : public ChatProvider {
 public:
  GroqProvider(HttpClient& http, std::string apiKey, std::string model, std::string baseUrl, int timeoutSeconds)
      : http_(http), key_(std::move(apiKey)), model_(std::move(model)), base_(std::move(baseUrl)), timeout_(timeoutSeconds) {}
  std::string name() const override { return "groq"; }
  std::string model() const override { return model_; }
  bool configured() const override { return !key_.empty(); }
  ProviderResult complete(const std::vector<ChatMessage>& messages) override;

 private:
  HttpClient& http_;
  std::string key_, model_, base_;
  int timeout_;
};

// A model running on this computer through Ollama: works offline.
class OllamaProvider : public ChatProvider {
 public:
  OllamaProvider(HttpClient& http, std::string baseUrl, std::string model, int timeoutSeconds)
      : http_(http), base_(std::move(baseUrl)), model_(std::move(model)), timeout_(timeoutSeconds) {}
  std::string name() const override { return "ollama"; }
  std::string model() const override { return model_; }
  bool configured() const override { return !base_.empty(); }
  ProviderResult complete(const std::vector<ChatMessage>& messages) override;

 private:
  HttpClient& http_;
  std::string base_, model_;
  int timeout_;
};

}  // namespace ai
