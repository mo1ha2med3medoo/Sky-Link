#include "services/auth_service.hpp"

#include <chrono>
#include <string>

#include "core/api_error.hpp"
#include "core/crypto.hpp"
#include "core/json_util.hpp"
#include "core/jwt.hpp"
#include "core/validation.hpp"
#include "core/validation_error.hpp"
#include "repositories/repositories.hpp"

namespace {

long long unixSeconds() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// Verified when the e-mail is unknown, so "no such user" and "wrong password" take the same time.
const std::string& dummyHash() {
  static const std::string h = crypto::hashPassword("not-a-real-password");
  return h;
}

[[noreturn]] void rateLimited(int retryAfter) {
  throw ApiError(429, "RATE_LIMITED", "Too many attempts. Please try again later.", nullptr, retryAfter);
}

}  // namespace

AuthService::AuthService(db::ConnectionPool& pool, std::string jwtSecret, int tokenTtlSeconds, int loginMaxFailures,
                         int loginWindowSeconds)
    : pool_(pool),
      secret_(std::move(jwtSecret)),
      ttl_(tokenTtlSeconds),
      loginByAccount_(loginMaxFailures, loginWindowSeconds),
      loginByIp_(loginMaxFailures * 6, loginWindowSeconds),
      registerByIp_(10, 3600) {}

std::string AuthService::issueToken(const User& u) const {
  jwt::Claims c;
  c.userId = u.id;
  c.role = u.role;
  c.issuedAt = unixSeconds();
  c.expiresAt = c.issuedAt + ttl_;
  return jwt::create(c, secret_);
}

AuthResult AuthService::registerUser(const nlohmann::json& body, const std::string& clientIp) {
  if (registerByIp_.blocked(clientIp)) rateLimited(registerByIp_.retryAfterSeconds(clientIp));
  registerByIp_.record(clientIp);

  using namespace validation;
  Validator v;
  NewUser nu;
  nu.fullName = trim(jsonString(body, "fullName"));
  nu.email = toLowerAscii(trim(jsonString(body, "email")));
  const std::string password = jsonString(body, "password");
  nu.phone = trim(jsonString(body, "phone"));
  nu.gender = toUpperAscii(trim(jsonString(body, "gender")));
  std::string language = jsonString(body, "language");
  if (!language.empty()) nu.language = language;

  if (!isValidPersonName(nu.fullName)) v.add("fullName", "Full name must be 2-120 characters");
  if (!isValidEmail(nu.email)) v.add("email", "A valid e-mail address is required");
  if (!isValidPassword(password)) v.add("password", "Password must be 8-128 characters with at least one letter and one digit");
  if (!nu.phone.empty() && !isValidPhone(nu.phone)) v.add("phone", "Phone number is not valid");
  if (!nu.gender.empty() && nu.gender != "M" && nu.gender != "F") v.add("gender", "Gender must be M or F");
  if (nu.language != "ar" && nu.language != "en") v.add("language", "Language must be ar or en");
  bool badCity = false;
  const auto city = jsonInteger(body, "cityId", badCity);
  if (badCity || (city && (*city < 1 || *city > 1000000000))) v.add("cityId", "cityId must be a positive integer");
  ensureValid(v);
  if (city) nu.cityId = static_cast<int>(*city);

  nu.passwordHash = crypto::hashPassword(password);  // CPU heavy: done before borrowing a connection

  auto lease = pool_.acquire();
  nanodbc::connection& conn = lease.conn();
  if (nu.cityId != 0 && !repo::cityExists(conn, nu.cityId))
    throw ApiError(400, "VALIDATION_ERROR", "One or more fields are invalid", nlohmann::json::parse(R"([{"field":"cityId","message":"City does not exist"}])"));
  if (repo::userByEmail(conn, nu.email)) throw ApiError(409, "EMAIL_TAKEN", "This e-mail is already registered");

  int id = 0;
  try {
    id = repo::insertUser(conn, nu);
  } catch (const std::exception& e) {
    if (std::string(e.what()).find("UQ_Users_Email") != std::string::npos)  // lost a race with another sign-up
      throw ApiError(409, "EMAIL_TAKEN", "This e-mail is already registered");
    throw;
  }
  auto user = repo::userById(conn, id);
  if (!user) throw std::runtime_error("new user not found");
  AuthResult r;
  r.user = *user;
  r.token = issueToken(*user);
  return r;
}

AuthResult AuthService::login(const nlohmann::json& body, const std::string& clientIp) {
  const std::string email = validation::toLowerAscii(validation::trim(jsonString(body, "email")));
  const std::string password = jsonString(body, "password");
  if (email.empty() || password.empty() || email.size() > 150 || password.size() > 128)
    throw ApiError(400, "VALIDATION_ERROR", "E-mail and password are required");

  const std::string accountKey = clientIp + "|" + email;
  if (loginByAccount_.blocked(accountKey)) rateLimited(loginByAccount_.retryAfterSeconds(accountKey));
  if (loginByIp_.blocked(clientIp)) rateLimited(loginByIp_.retryAfterSeconds(clientIp));

  std::optional<User> user;
  {
    auto lease = pool_.acquire();
    user = repo::userByEmail(lease.conn(), email);
  }
  const bool passwordOk = crypto::verifyPassword(password, user ? user->passwordHash : dummyHash());
  if (!user || !user->active || !passwordOk) {
    loginByAccount_.record(accountKey);
    loginByIp_.record(clientIp);
    throw ApiError(401, "INVALID_CREDENTIALS", "Incorrect e-mail or password");
  }
  loginByAccount_.reset(accountKey);

  AuthResult r;
  r.user = *user;
  r.token = issueToken(*user);
  return r;
}

User AuthService::me(int userId) {
  auto lease = pool_.acquire();
  auto user = repo::userById(lease.conn(), userId);
  if (!user || !user->active) throw ApiError(401, "UNAUTHORIZED", "Account no longer exists");
  return *user;
}
