#include <string>

#include <gtest/gtest.h>

#include "core/crypto.hpp"
#include "core/jwt.hpp"
#include "core/rate_limiter.hpp"
#include "core/validation.hpp"

// ---------------------------------------------------------------- crypto
TEST(Crypto, HexRoundTripAndErrors) {
  const std::string bytes("\x00\x01\xab\xff", 4);
  EXPECT_EQ(crypto::toHex(bytes), "0001abff");
  EXPECT_EQ(crypto::fromHex("0001ABFF"), bytes);
  EXPECT_THROW(crypto::fromHex("abc"), std::invalid_argument);
  EXPECT_THROW(crypto::fromHex("zz"), std::invalid_argument);
}

TEST(Crypto, HmacSha256KnownVector) {  // RFC 4231, test case 2
  EXPECT_EQ(crypto::toHex(crypto::hmacSha256("Jefe", "what do ya want for nothing?")),
            "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
}

TEST(Crypto, Pbkdf2KnownVectors) {
  EXPECT_EQ(crypto::toHex(crypto::pbkdf2Sha256("password", "salt", 1, 32)),
            "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
  EXPECT_EQ(crypto::toHex(crypto::pbkdf2Sha256("password", "salt", 2, 32)),
            "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43");
}

TEST(Crypto, ConstantTimeEquals) {
  EXPECT_TRUE(crypto::constantTimeEquals("abc", "abc"));
  EXPECT_FALSE(crypto::constantTimeEquals("abc", "abd"));
  EXPECT_FALSE(crypto::constantTimeEquals("abc", "abcd"));
  EXPECT_TRUE(crypto::constantTimeEquals("", ""));
}

TEST(Crypto, Base64UrlRoundTrip) {
  for (std::size_t n = 0; n < 40; ++n) {
    std::string bytes;
    for (std::size_t i = 0; i < n; ++i) bytes.push_back(static_cast<char>((i * 37 + n) & 0xFF));
    const std::string enc = crypto::base64UrlEncode(bytes);
    EXPECT_TRUE(enc.find('=') == std::string::npos && enc.find('+') == std::string::npos && enc.find('/') == std::string::npos);
    const auto dec = crypto::base64UrlDecode(enc);
    ASSERT_TRUE(dec.has_value());
    EXPECT_EQ(*dec, bytes);
  }
  EXPECT_EQ(crypto::base64UrlEncode("Many hands make light work."), "TWFueSBoYW5kcyBtYWtlIGxpZ2h0IHdvcmsu");
  EXPECT_FALSE(crypto::base64UrlDecode("ab$d").has_value());
  EXPECT_FALSE(crypto::base64UrlDecode("a").has_value());
}

TEST(Password, HashAndVerify) {
  const std::string h = crypto::hashPassword("Correct#Horse9", 2000);
  EXPECT_TRUE(crypto::verifyPassword("Correct#Horse9", h));
  EXPECT_FALSE(crypto::verifyPassword("correct#horse9", h));
  EXPECT_FALSE(crypto::verifyPassword("", h));
  EXPECT_TRUE(h.rfind("pbkdf2$sha256$2000$", 0) == 0);
  EXPECT_FALSE(h == crypto::hashPassword("Correct#Horse9", 2000));  // random salt each time
}

TEST(Password, RejectsMalformedStoredValues) {
  EXPECT_FALSE(crypto::verifyPassword("x", ""));
  EXPECT_FALSE(crypto::verifyPassword("x", "plaintext"));
  EXPECT_FALSE(crypto::verifyPassword("x", "pbkdf2$sha256$abc$00$00"));
  EXPECT_FALSE(crypto::verifyPassword("x", "pbkdf2$sha256$10$00ff$00ff"));       // too few iterations
  EXPECT_FALSE(crypto::verifyPassword("x", "pbkdf2$sha1$120000$00ff$00ff"));
  EXPECT_FALSE(crypto::verifyPassword("x", "pbkdf2$sha256$120000$zz$00ff"));
  EXPECT_FALSE(crypto::verifyPassword("x", "pbkdf2$sha256$120000$00ff"));
}

TEST(Password, SeedDemoAccountsVerify) {  // hashes copied from database/seed.sql
  EXPECT_TRUE(crypto::verifyPassword("Admin@12345", "pbkdf2$sha256$120000$aac93143bef3b1d28962d22f9ca74d4f$56d7fa1a0516a348ba858454718e65f3eab605c88229cf1b5a53c75140dffb0a"));
  EXPECT_FALSE(crypto::verifyPassword("Admin@12346", "pbkdf2$sha256$120000$aac93143bef3b1d28962d22f9ca74d4f$56d7fa1a0516a348ba858454718e65f3eab605c88229cf1b5a53c75140dffb0a"));
  EXPECT_TRUE(crypto::verifyPassword("User@12345", "pbkdf2$sha256$120000$a9a7052027a8dc4000530ff60f2e453c$2d37f91a941ca1c97d5af21a39d725fd426c3ee7de9f5f245c4da0a5b8580551"));
}

// ---------------------------------------------------------------- jwt
TEST(Jwt, CreateAndVerify) {
  jwt::Claims c;
  c.userId = 42;
  c.role = "Admin";
  c.issuedAt = 1000;
  c.expiresAt = 5000;
  const std::string token = jwt::create(c, "secret-key");
  const auto v = jwt::verify(token, "secret-key", 2000);
  ASSERT_TRUE(v.has_value());
  EXPECT_EQ(v->userId, 42);
  EXPECT_EQ(v->role, "Admin");
  EXPECT_EQ(v->expiresAt, 5000LL);
}

TEST(Jwt, RejectsWrongSecretExpiredAndTampered) {
  jwt::Claims c;
  c.userId = 7;
  c.role = "User";
  c.issuedAt = 1000;
  c.expiresAt = 5000;
  const std::string token = jwt::create(c, "secret-key");
  EXPECT_FALSE(jwt::verify(token, "other-secret", 2000).has_value());
  EXPECT_FALSE(jwt::verify(token, "secret-key", 5000).has_value());  // expired exactly at exp
  EXPECT_FALSE(jwt::verify(token, "secret-key", 9999).has_value());

  // Swap in a payload that claims to be an admin but keep the old signature.
  jwt::Claims evil = c;
  evil.role = "Admin";
  const std::string forged = jwt::create(evil, "attacker-secret");
  const std::string mixed = forged.substr(0, forged.rfind('.')) + token.substr(token.rfind('.'));
  EXPECT_FALSE(jwt::verify(mixed, "secret-key", 2000).has_value());
}

TEST(Jwt, RejectsGarbageAndAlgNone) {
  EXPECT_FALSE(jwt::verify("", "k", 0).has_value());
  EXPECT_FALSE(jwt::verify("abc", "k", 0).has_value());
  EXPECT_FALSE(jwt::verify("a.b", "k", 0).has_value());
  EXPECT_FALSE(jwt::verify("a.b.c.d", "k", 0).has_value());
  const std::string none = crypto::base64UrlEncode("{\"alg\":\"none\",\"typ\":\"JWT\"}") + "." +
                           crypto::base64UrlEncode("{\"sub\":1,\"role\":\"Admin\",\"iat\":1,\"exp\":99999999999}") + ".";
  EXPECT_FALSE(jwt::verify(none, "k", 10).has_value());
}

// ---------------------------------------------------------------- validation
using namespace validation;

TEST(Validation, Email) {
  for (const char* ok : {"user1@visa-demo.example", "a.b+c@mail.example.org", "x_y@d-1.io"})
    EXPECT_TRUE(isValidEmail(ok));
  for (const char* bad : {"", "plain", "a@b", "@x.com", "a@@x.com", "a b@x.com", ".a@x.com", "a..b@x.com", "a@x..com",
                           "a@-x.com", "a@x.c", "a@x.com.", "مستخدم@x.com"})
    EXPECT_FALSE(isValidEmail(bad));
}

TEST(Validation, PasswordPassportPhoneName) {
  EXPECT_TRUE(isValidPassword("abcdefg1"));
  EXPECT_FALSE(isValidPassword("abcdefgh"));
  EXPECT_FALSE(isValidPassword("12345678"));
  EXPECT_FALSE(isValidPassword("a1"));
  EXPECT_TRUE(isValidPassport("A12345678"));
  EXPECT_FALSE(isValidPassport("a12345678"));
  EXPECT_FALSE(isValidPassport("A123"));
  EXPECT_FALSE(isValidPassport("A12345-678"));
  EXPECT_TRUE(isValidPhone("+20 100 000 0011"));
  EXPECT_FALSE(isValidPhone("12ab56"));
  EXPECT_TRUE(isValidPersonName("Ahmed Hassan"));
  EXPECT_TRUE(isValidPersonName("محمد وليد"));
  EXPECT_FALSE(isValidPersonName("A"));
  EXPECT_FALSE(isValidPersonName("   "));
  EXPECT_FALSE(isValidPersonName(std::string("Bad\x01Name")));
}

TEST(Validation, DatesParseStrictly) {
  EXPECT_TRUE(parseDate("2026-02-28").has_value());
  EXPECT_FALSE(parseDate("2026-02-29").has_value());
  EXPECT_TRUE(parseDate("2028-02-29").has_value());
  EXPECT_FALSE(parseDate("2100-02-29").has_value());
  EXPECT_FALSE(parseDate("2026-13-01").has_value());
  EXPECT_FALSE(parseDate("2026-00-10").has_value());
  EXPECT_FALSE(parseDate("2026-1-1").has_value());
  EXPECT_FALSE(parseDate("2026/01/01").has_value());
  EXPECT_FALSE(parseDate("20260101").has_value());
  EXPECT_FALSE(parseDate("").has_value());
  EXPECT_EQ(formatDate(*parseDate("2026-03-09")), "2026-03-09");
}

TEST(Validation, DateArithmetic) {
  const Date a = *parseDate("2026-10-31");
  EXPECT_EQ(formatDate(addDays(a, 1)), "2026-11-01");
  EXPECT_EQ(formatDate(addDays(a, -31)), "2026-09-30");
  EXPECT_EQ(formatDate(addDays(*parseDate("2028-02-28"), 1)), "2028-02-29");
  EXPECT_EQ(formatDate(addMonths(*parseDate("2026-08-31"), 6)), "2027-02-28");
  EXPECT_EQ(formatDate(addMonths(*parseDate("2027-08-31"), 6)), "2028-02-29");
  EXPECT_EQ(formatDate(addMonths(a, 12)), "2027-10-31");
  EXPECT_EQ(toDayNumber(*parseDate("1970-01-01")), 0LL);
  EXPECT_EQ(toDayNumber(*parseDate("2026-01-01")) - toDayNumber(*parseDate("2025-01-01")), 365LL);
  EXPECT_EQ(compareDates(*parseDate("2026-01-01"), *parseDate("2026-01-02")), -1);
  EXPECT_EQ(compareDates(*parseDate("2026-01-02"), *parseDate("2026-01-02")), 0);
  EXPECT_EQ(compareDates(*parseDate("2027-01-01"), *parseDate("2026-12-31")), 1);
  for (long long n = -800; n < 800; n += 13) EXPECT_EQ(toDayNumber(fromDayNumber(n * 37)), n * 37);
}

// ---------------------------------------------------------------- rate limiter
TEST(AttemptLimiter, BlocksAfterMaxAttemptsAndRecoversAfterWindow) {
  AttemptLimiter limiter(3, 60);
  EXPECT_FALSE(limiter.blocked("k", 100));
  limiter.record("k", 100);
  limiter.record("k", 110);
  EXPECT_FALSE(limiter.blocked("k", 111));
  limiter.record("k", 120);
  EXPECT_TRUE(limiter.blocked("k", 121));
  EXPECT_EQ(limiter.retryAfterSeconds("k", 121), 39);  // oldest attempt (100) leaves the window at 160
  EXPECT_FALSE(limiter.blocked("k", 160));             // the 100 attempt expired, 2 left
  EXPECT_EQ(limiter.retryAfterSeconds("k", 160), 0);
}

TEST(AttemptLimiter, KeysAreIndependentAndResetWorks) {
  AttemptLimiter limiter(2, 60);
  limiter.record("a", 0);
  limiter.record("a", 1);
  EXPECT_TRUE(limiter.blocked("a", 2));
  EXPECT_FALSE(limiter.blocked("b", 2));
  limiter.reset("a");
  EXPECT_FALSE(limiter.blocked("a", 3));
}
