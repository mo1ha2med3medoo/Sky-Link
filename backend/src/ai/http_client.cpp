#include "ai/http_client.hpp"

#include <curl/curl.h>

namespace ai {
namespace {

constexpr std::size_t kMaxBody = 1 << 20;  // 1 MB is far more than any chat answer

std::size_t onData(char* ptr, std::size_t size, std::size_t count, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  const std::size_t n = size * count;
  if (out->size() + n > kMaxBody) return 0;  // stops the transfer
  out->append(ptr, n);
  return n;
}

struct CurlGlobal {
  CurlGlobal() { curl_global_init(CURL_GLOBAL_DEFAULT); }
  ~CurlGlobal() { curl_global_cleanup(); }
};

}  // namespace

HttpResponse CurlHttpClient::postJson(const std::string& url, const std::vector<std::string>& headers, const std::string& body, int timeoutSeconds) {
  static CurlGlobal global;
  HttpResponse res;
  CURL* handle = curl_easy_init();
  if (!handle) {
    res.error = "could not start the HTTP client";
    return res;
  }
  curl_slist* list = nullptr;
  for (const std::string& h : headers) list = curl_slist_append(list, h.c_str());
  curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
  curl_easy_setopt(handle, CURLOPT_POST, 1L);
  curl_easy_setopt(handle, CURLOPT_POSTFIELDS, body.c_str());
  curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
  curl_easy_setopt(handle, CURLOPT_HTTPHEADER, list);
  curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, &onData);
  curl_easy_setopt(handle, CURLOPT_WRITEDATA, &res.body);
  curl_easy_setopt(handle, CURLOPT_TIMEOUT, static_cast<long>(timeoutSeconds));
  curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, 4L);
  curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 0L);
  const CURLcode rc = curl_easy_perform(handle);
  if (rc != CURLE_OK) {
    res.error = curl_easy_strerror(rc);
    res.body.clear();
  } else {
    long code = 0;
    curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &code);
    res.status = static_cast<int>(code);
  }
  curl_slist_free_all(list);
  curl_easy_cleanup(handle);
  return res;
}

}  // namespace ai
