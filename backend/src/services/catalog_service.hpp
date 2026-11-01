#pragma once
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "algorithms/searching.hpp"
#include "db/pool.hpp"
#include "models/models.hpp"

struct CatalogSnapshot {
  std::vector<Country> countries;
  std::vector<VisaType> visaTypes;
  std::vector<City> cities;
  std::vector<Center> centers;
  algo::PrefixIndex countryIndex;  // English + Arabic names -> country id
};

struct VisaSearch {
  std::string country, type, q;
  std::string sortBy = "country";   // fee | processingDays | country | type
  std::string order = "asc";        // asc | desc
  std::string algorithm = "merge";  // merge | quick (both are our own implementations)
  std::optional<double> maxFee;
  std::optional<int> maxProcessingDays;
};

struct VisaDetail {
  VisaRow visa;
  std::vector<RequiredDoc> documents;
};

class CatalogService {
 public:
  explicit CatalogService(db::ConnectionPool& pool) : pool_(pool) {}

  void reload();  // re-reads the small reference tables (also call after admin edits)
  std::shared_ptr<const CatalogSnapshot> snapshot();

  std::vector<VisaRow> searchVisas(const VisaSearch& search);
  VisaDetail visaDetail(int visaId);
  std::vector<Country> searchCountries(const std::string& q, std::size_t limit);

 private:
  db::ConnectionPool& pool_;
  std::mutex m_;
  std::shared_ptr<const CatalogSnapshot> snap_;
};
