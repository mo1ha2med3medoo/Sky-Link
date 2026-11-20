#pragma once
#include <string>
#include <vector>

namespace ai {

struct HttpResponse {
  int status = 0;    // 0 when the server could not be reached
  std::string body;
  std::string error; // short reason when status is 0 (never contains the request)
};

// A tiny HTTP interface so the AI providers can be tested without a network.
class HttpClient {
 public:
  virtual ~HttpClient() = default;
  virtual HttpResponse postJson(const std::string& url, const std::vector<std::string>& headers, const std::string& body, int timeoutSeconds) = 0;
};

// The real one, built on libcurl (already a dependency of the project).
class CurlHttpClient : public HttpClient {
 public:
  HttpResponse postJson(const std::string& url, const std::vector<std::string>& headers, const std::string& body, int timeoutSeconds) override;
};

}  // namespace ai
