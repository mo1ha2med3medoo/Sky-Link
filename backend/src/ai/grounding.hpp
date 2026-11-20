#pragma once
// Builds the FACTS the AI may use, from the real catalog: fees, processing times and centers for the
// countries, visa types and centers the question mentions. The model is told to use only these facts,
// so it cannot make up prices. Pure code: the data is passed in.
#include <cstddef>
#include <functional>
#include <iomanip>
#include <initializer_list>
#include <sstream>
#include <string>
#include <vector>

#include "algorithms/text.hpp"
#include "models/models.hpp"

namespace ai {

struct GroundingData {
  std::vector<Country> countries;
  std::vector<VisaType> types;
  std::vector<Center> centers;
  std::vector<City> cities;
  std::function<std::vector<VisaRow>(int countryId)> visasOf;  // the visas offered for a country
};

namespace detail {

// Latin names must match whole words ("oman" is not inside "woman"); Arabic names may carry prefixes (لتركيا).
inline bool mentions(const std::string& normalizedQuestion, const std::string& name) {
  const std::string n = algo::text::normalize(name);
  if (n.size() < 3) return false;
  std::size_t from = 0;
  const bool ascii = static_cast<unsigned char>(n[0]) < 0x80;
  while (true) {
    const std::size_t at = normalizedQuestion.find(n, from);
    if (at == std::string::npos) return false;
    if (!ascii) return true;
    const bool leftOk = at == 0 || !((normalizedQuestion[at - 1] >= 'a' && normalizedQuestion[at - 1] <= 'z') || (normalizedQuestion[at - 1] >= '0' && normalizedQuestion[at - 1] <= '9'));
    const std::size_t e = at + n.size();
    const bool rightOk = e >= normalizedQuestion.size() || !(normalizedQuestion[e] >= 'a' && normalizedQuestion[e] <= 'z');
    if (leftOk && rightOk) return true;
    from = at + 1;
  }
}

inline bool anyWord(const std::string& q, std::initializer_list<const char*> words) {
  for (const char* w : words)
    if (q.find(algo::text::normalize(w)) != std::string::npos) return true;
  return false;
}

inline std::string money(double v) {
  std::ostringstream o;
  o << std::fixed << std::setprecision(v == static_cast<long long>(v) ? 0 : 2) << v;
  return o.str();
}

inline std::string visaLine(const VisaRow& v) {
  std::ostringstream o;
  o << "- " << v.countryNameEn << " (" << v.countryNameAr << ") / " << v.typeNameEn << " (" << v.typeNameAr << "): fee " << money(v.fee) << " " << v.currency
    << ", processing " << v.processingDays << " days, valid " << v.validityDays << " days, maximum stay " << v.maxStayDays << " days.\n";
  return o.str();
}

}  // namespace detail

inline std::string buildFacts(const std::string& question, const GroundingData& d, std::size_t maxChars = 1800) {
  const std::string q = algo::text::normalize(question);
  std::vector<const Country*> countries;
  std::vector<const VisaType*> types;
  for (const Country& c : d.countries)
    if (detail::mentions(q, c.nameEn) || detail::mentions(q, c.nameAr)) countries.push_back(&c);
  for (const VisaType& t : d.types)
    if (detail::mentions(q, t.nameEn) || detail::mentions(q, t.nameAr) || detail::mentions(q, t.code)) types.push_back(&t);
  if (countries.size() > 3) countries.resize(3);

  std::string facts;
  if (!countries.empty() || !types.empty()) {
    facts += "Visa catalog (fee, processing and validity times):\n";
    std::size_t lines = 0;
    auto add = [&](const std::vector<VisaRow>& rows) {
      for (const VisaRow& v : rows) {
        bool typeOk = types.empty();
        for (const VisaType* t : types) typeOk = typeOk || t->id == v.typeId;
        if (!typeOk || lines >= 14) continue;
        facts += detail::visaLine(v);
        ++lines;
      }
    };
    if (!countries.empty()) {
      for (const Country* c : countries) add(d.visasOf ? d.visasOf(c->id) : std::vector<VisaRow>{});
    } else {
      for (std::size_t i = 0; i < d.countries.size() && i < 10; ++i) add(d.visasOf ? d.visasOf(d.countries[i].id) : std::vector<VisaRow>{});
    }
    if (lines == 0) facts += "(no matching visas)\n";
  } else {
    facts += "Countries with visas on SkyLink:";
    for (std::size_t i = 0; i < d.countries.size() && i < 25; ++i) facts += (i ? ", " : " ") + d.countries[i].nameEn;
    facts += ".\nVisa types:";
    for (std::size_t i = 0; i < d.types.size(); ++i) facts += (i ? ", " : " ") + d.types[i].nameEn;
    facts += ".\nFor the fee or time of a specific visa the user must name the country (and the visa type).\n";
  }

  if (detail::anyWord(q, {"center", "centre", "location", "address", "where", "city", "مركز", "مراكز", "عنوان", "مدينه", "فين", "اقرب"})) {
    facts += "Centers:\n";
    std::size_t n = 0;
    for (const Center& c : d.centers) {
      if (n++ >= 15) break;
      std::string city;
      for (const City& ci : d.cities)
        if (ci.id == c.cityId) city = ci.nameEn + " (" + ci.nameAr + ")";
      facts += "- " + c.code + ": " + c.nameEn + " (" + c.nameAr + ")" + (city.empty() ? "" : ", " + city) + "\n";
    }
  }
  if (facts.size() > maxChars) facts = facts.substr(0, facts.rfind('\n', maxChars) == std::string::npos ? maxChars : facts.rfind('\n', maxChars) + 1);
  return facts;
}

}  // namespace ai
