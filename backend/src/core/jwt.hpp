#pragma once
// Minimal HS256 JSON Web Token. We only ever accept tokens we signed ourselves: the header must be
// exactly our fixed header, so "alg":"none" and algorithm-confusion tricks are rejected.
#include <optional>
#include <string>

namespace jwt {

struct Claims {
  int userId = 0;
  std::string role;  // "User", "Admin" or "Agent"
  long long issuedAt = 0;
  long long expiresAt = 0;
};

std::string create(const Claims& claims, const std::string& secret);

// Returns the claims when the signature is valid and the token is not expired at nowSeconds.
std::optional<Claims> verify(const std::string& token, const std::string& secret, long long nowSeconds);

}  // namespace jwt
