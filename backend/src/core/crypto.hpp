#pragma once
// Cryptographic helpers on top of OpenSSL: PBKDF2 password hashing, HMAC-SHA256, random bytes.
// Password hash format (same as database/seed.sql): pbkdf2$sha256$<iterations>$<saltHex>$<hashHex>
#include <optional>
#include <string>

namespace crypto {

std::string toHex(const std::string& bytes);
std::string fromHex(const std::string& hex);  // throws std::invalid_argument on bad input
std::string randomBytes(std::size_t n);
std::string hmacSha256(const std::string& key, const std::string& data);  // raw 32 bytes
std::string pbkdf2Sha256(const std::string& password, const std::string& salt, int iterations, std::size_t keyLen);
bool constantTimeEquals(const std::string& a, const std::string& b);

std::string base64UrlEncode(const std::string& bytes);                  // no padding
std::optional<std::string> base64UrlDecode(const std::string& text);    // nullopt if invalid

constexpr int kPasswordIterations = 120000;
std::string hashPassword(const std::string& password, int iterations = kPasswordIterations);
bool verifyPassword(const std::string& password, const std::string& stored);

}  // namespace crypto
