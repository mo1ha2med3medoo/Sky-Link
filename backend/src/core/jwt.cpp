#include "core/jwt.hpp"

#include <cstdlib>

#include "core/crypto.hpp"

namespace jwt {
namespace {

const char* kHeaderJson = "{\"alg\":\"HS256\",\"typ\":\"JWT\"}";

std::string headerB64() { return crypto::base64UrlEncode(kHeaderJson); }

// The payload is only parsed after the signature has been verified, so it is always our own output.
std::optional<long long> extractInt(const std::string& json, const std::string& key) {
  const std::string needle = "\"" + key + "\":";
  const std::size_t pos = json.find(needle);
  if (pos == std::string::npos) return std::nullopt;
  const char* begin = json.c_str() + pos + needle.size();
  char* end = nullptr;
  const long long v = std::strtoll(begin, &end, 10);
  if (end == begin) return std::nullopt;
  return v;
}

std::optional<std::string> extractString(const std::string& json, const std::string& key) {
  const std::string needle = "\"" + key + "\":\"";
  const std::size_t pos = json.find(needle);
  if (pos == std::string::npos) return std::nullopt;
  const std::size_t start = pos + needle.size();
  const std::size_t end = json.find('"', start);
  if (end == std::string::npos) return std::nullopt;
  return json.substr(start, end - start);
}

}  // namespace

std::string create(const Claims& c, const std::string& secret) {
  std::string role;
  for (char ch : c.role)
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) role.push_back(ch);  // roles are plain words
  const std::string payload = "{\"sub\":" + std::to_string(c.userId) + ",\"role\":\"" + role +
                              "\",\"iat\":" + std::to_string(c.issuedAt) + ",\"exp\":" + std::to_string(c.expiresAt) + "}";
  const std::string signingInput = headerB64() + "." + crypto::base64UrlEncode(payload);
  return signingInput + "." + crypto::base64UrlEncode(crypto::hmacSha256(secret, signingInput));
}

std::optional<Claims> verify(const std::string& token, const std::string& secret, long long nowSeconds) {
  const std::size_t d1 = token.find('.');
  if (d1 == std::string::npos) return std::nullopt;
  const std::size_t d2 = token.find('.', d1 + 1);
  if (d2 == std::string::npos || token.find('.', d2 + 1) != std::string::npos) return std::nullopt;

  const std::string header = token.substr(0, d1);
  const std::string payloadB64 = token.substr(d1 + 1, d2 - d1 - 1);
  const std::string sigB64 = token.substr(d2 + 1);
  if (header != headerB64()) return std::nullopt;

  const auto sig = crypto::base64UrlDecode(sigB64);
  if (!sig) return std::nullopt;
  const std::string expected = crypto::hmacSha256(secret, token.substr(0, d2));
  if (!crypto::constantTimeEquals(*sig, expected)) return std::nullopt;

  const auto payload = crypto::base64UrlDecode(payloadB64);
  if (!payload) return std::nullopt;
  const auto sub = extractInt(*payload, "sub");
  const auto iat = extractInt(*payload, "iat");
  const auto exp = extractInt(*payload, "exp");
  const auto role = extractString(*payload, "role");
  if (!sub || !iat || !exp || !role) return std::nullopt;
  if (*exp <= nowSeconds) return std::nullopt;

  Claims c;
  c.userId = static_cast<int>(*sub);
  c.role = *role;
  c.issuedAt = *iat;
  c.expiresAt = *exp;
  return c;
}

}  // namespace jwt
