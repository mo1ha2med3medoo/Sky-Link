#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "algorithms/searching.hpp"
#include "algorithms/text.hpp"

using algo::PrefixIndex;
using algo::text::normalize;
using algo::text::tokenize;

TEST(Text, NormalizeEnglish) {
  EXPECT_EQ(normalize("  Cairo  "), "cairo");
  EXPECT_EQ(normalize("ALEXANDRIA"), "alexandria");
  EXPECT_EQ(normalize("New   York\t City"), "new york city");
  EXPECT_EQ(normalize(""), "");
  EXPECT_EQ(normalize("   "), "");
}

TEST(Text, NormalizeArabicVariants) {
  EXPECT_EQ(normalize("أسوان"), normalize("اسوان"));
  EXPECT_EQ(normalize("إسطنبول"), normalize("اسطنبول"));
  EXPECT_EQ(normalize("القاهرة"), normalize("القاهره"));
  EXPECT_EQ(normalize("مَكَّةَ"), normalize("مكة"));  // diacritics removed
  EXPECT_EQ(normalize("٢٠٢٦"), "2026");              // Arabic-Indic digits
}

TEST(Text, NormalizeSurvivesInvalidUtf8) {
  const std::string out = normalize(std::string("\xff\xfe abc"));
  ASSERT_GE(out.size(), static_cast<std::size_t>(3));
  EXPECT_EQ(out.substr(out.size() - 3), "abc");
}

TEST(Text, Tokenize) {
  EXPECT_EQ(tokenize("saudi arabia"), (std::vector<std::string>{"saudi", "arabia"}));
  EXPECT_EQ(tokenize("united-arab emirates"), (std::vector<std::string>{"united", "arab", "emirates"}));
  EXPECT_TRUE(tokenize("").empty());
  EXPECT_TRUE(tokenize(" - ").empty());
}

namespace {
PrefixIndex countryIndex() {
  PrefixIndex idx;
  idx.add("Saudi Arabia", 0);
  idx.add("السعودية", 0);
  idx.add("United Arab Emirates", 1);
  idx.add("الإمارات", 1);
  idx.add("United Kingdom", 2);
  idx.add("Turkey", 3);
  idx.add("تركيا", 3);
  idx.add("Thailand", 4);
  idx.add("تايلاند", 4);
  idx.build();
  return idx;
}
}  // namespace

TEST(PrefixIndex, FindPrefixEnglishIsCaseInsensitive) {
  const PrefixIndex idx = countryIndex();
  EXPECT_EQ(idx.findPrefix("sau"), (std::vector<std::size_t>{0}));
  EXPECT_EQ(idx.findPrefix("SAU"), (std::vector<std::size_t>{0}));
  EXPECT_EQ(idx.findPrefix("united"), (std::vector<std::size_t>{1, 2}));  // alphabetical by matched text
  EXPECT_EQ(idx.findPrefix("t"), (std::vector<std::size_t>{4, 3}));       // thailand < turkey
}

TEST(PrefixIndex, FindPrefixArabic) {
  const PrefixIndex idx = countryIndex();
  EXPECT_EQ(idx.findPrefix("السع"), (std::vector<std::size_t>{0}));
  EXPECT_EQ(idx.findPrefix("تا"), (std::vector<std::size_t>{4}));
  EXPECT_EQ(idx.findPrefix("الأم"), (std::vector<std::size_t>{1}));  // typed with أ, stored with إ
}

TEST(PrefixIndex, EmptyUnknownAndLimit) {
  const PrefixIndex idx = countryIndex();
  EXPECT_TRUE(idx.findPrefix("").empty());
  EXPECT_TRUE(idx.findPrefix("zzz").empty());
  EXPECT_EQ(idx.findPrefix("t", 1), (std::vector<std::size_t>{4}));
  EXPECT_TRUE(idx.findPrefix("t", 0).empty());
}

TEST(PrefixIndex, FindKeywordsMatchesInsideNames) {
  const PrefixIndex idx = countryIndex();
  EXPECT_EQ(idx.findKeywords("arab"), (std::vector<std::size_t>{0, 1}));
  EXPECT_EQ(idx.findKeywords("kingdom"), (std::vector<std::size_t>{2}));
  EXPECT_EQ(idx.findKeywords("united emirates"), (std::vector<std::size_t>{1}));
  EXPECT_EQ(idx.findKeywords("united"), (std::vector<std::size_t>{1, 2}));
  EXPECT_TRUE(idx.findKeywords("xyz").empty());
}

TEST(PrefixIndex, RequiresBuildAndRebuildsAfterAdd) {
  PrefixIndex idx;
  idx.add("Cairo", 7);
  EXPECT_THROW(idx.findPrefix("c"), std::logic_error);
  idx.build();
  EXPECT_EQ(idx.findPrefix("c"), (std::vector<std::size_t>{7}));
  idx.add("Casablanca", 8);
  EXPECT_THROW(idx.findPrefix("c"), std::logic_error);  // dirty again until build()
  idx.build();
  EXPECT_EQ(idx.findPrefix("c"), (std::vector<std::size_t>{7, 8}));
}
