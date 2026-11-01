#include "services/catalog_service.hpp"

#include <unordered_set>

#include "algorithms/sorting.hpp"
#include "core/api_error.hpp"
#include "core/validation.hpp"
#include "repositories/repositories.hpp"

void CatalogService::reload() {
  auto fresh = std::make_shared<CatalogSnapshot>();
  {
    auto lease = pool_.acquire();
    nanodbc::connection& conn = lease.conn();
    fresh->countries = repo::countries(conn);
    fresh->visaTypes = repo::visaTypes(conn);
    fresh->cities = repo::cities(conn);
    fresh->centers = repo::centers(conn);
  }
  for (const Country& c : fresh->countries) {
    fresh->countryIndex.add(c.nameEn, static_cast<std::size_t>(c.id));
    fresh->countryIndex.add(c.nameAr, static_cast<std::size_t>(c.id));
    fresh->countryIndex.add(c.code, static_cast<std::size_t>(c.id));
  }
  fresh->countryIndex.build();
  std::lock_guard<std::mutex> lock(m_);
  snap_ = fresh;
}

std::shared_ptr<const CatalogSnapshot> CatalogService::snapshot() {
  {
    std::lock_guard<std::mutex> lock(m_);
    if (snap_) return snap_;
  }
  reload();  // first use (or the start-up load failed)
  std::lock_guard<std::mutex> lock(m_);
  return snap_;
}

std::vector<Country> CatalogService::searchCountries(const std::string& q, std::size_t limit) {
  auto snap = snapshot();
  std::vector<Country> out;
  std::unordered_set<int> seen;
  auto addIds = [&](const std::vector<std::size_t>& ids) {
    for (std::size_t id : ids) {
      if (out.size() >= limit) return;
      if (!seen.insert(static_cast<int>(id)).second) continue;
      for (const Country& c : snap->countries)
        if (c.id == static_cast<int>(id)) {
          out.push_back(c);
          break;
        }
    }
  };
  addIds(snap->countryIndex.findPrefix(q));        // names that start with the text first
  addIds(snap->countryIndex.findKeywords(q));      // then names that contain a word starting with it
  return out;
}

std::vector<VisaRow> CatalogService::searchVisas(const VisaSearch& s) {
  validation::Validator v;
  if (s.sortBy != "fee" && s.sortBy != "processingDays" && s.sortBy != "country" && s.sortBy != "type")
    v.add("sortBy", "sortBy must be fee, processingDays, country or type");
  if (s.order != "asc" && s.order != "desc") v.add("order", "order must be asc or desc");
  if (s.algorithm != "merge" && s.algorithm != "quick") v.add("algorithm", "algorithm must be merge or quick");
  if (s.maxFee && *s.maxFee < 0) v.add("maxFee", "maxFee must be >= 0");
  if (s.maxProcessingDays && *s.maxProcessingDays < 0) v.add("maxProcessingDays", "maxProcessingDays must be >= 0");
  if (!v.ok()) {
    nlohmann::json details = nlohmann::json::array();
    for (const auto& e : v.errors()) {
      nlohmann::json item;
      item["field"] = e.field;
      item["message"] = e.message;
      details.push_back(item);
    }
    throw ApiError(400, "VALIDATION_ERROR", "One or more query parameters are invalid", details);
  }

  VisaFilter f;
  f.country = validation::toUpperAscii(validation::trim(s.country));
  f.type = validation::toUpperAscii(validation::trim(s.type));
  if (s.maxFee) {
    f.hasMaxFee = true;
    f.maxFee = *s.maxFee;
  }
  if (s.maxProcessingDays) {
    f.hasMaxDays = true;
    f.maxProcessingDays = *s.maxProcessingDays;
  }
  if (!validation::trim(s.q).empty()) {
    f.restrictCountryIds = true;
    auto snap = snapshot();
    std::unordered_set<int> seen;
    for (std::size_t id : snap->countryIndex.findPrefix(s.q))
      if (seen.insert(static_cast<int>(id)).second) f.countryIds.push_back(static_cast<int>(id));
    for (std::size_t id : snap->countryIndex.findKeywords(s.q))
      if (seen.insert(static_cast<int>(id)).second) f.countryIds.push_back(static_cast<int>(id));
  }

  std::vector<VisaRow> rows;
  {
    auto lease = pool_.acquire();
    rows = repo::visas(lease.conn(), f);
  }

  // Sorting is done by our own algorithms (not SQL ORDER BY) so the project's sort code is what runs.
  const std::string key = s.sortBy;
  const bool desc = s.order == "desc";
  auto sign = [](int c) { return c < 0 ? -1 : (c > 0 ? 1 : 0); };
  auto cmp = [key, desc, sign](const VisaRow& a, const VisaRow& b) {
    int c = 0;
    if (key == "fee") c = a.fee < b.fee ? -1 : (a.fee > b.fee ? 1 : 0);
    else if (key == "processingDays") c = a.processingDays < b.processingDays ? -1 : (a.processingDays > b.processingDays ? 1 : 0);
    else if (key == "country") c = sign(a.countryNameEn.compare(b.countryNameEn));
    else c = sign(a.typeNameEn.compare(b.typeNameEn));
    if (c != 0) return desc ? c > 0 : c < 0;
    return a.id < b.id;  // deterministic tie-break
  };
  if (s.algorithm == "quick") algo::quickSort(rows, cmp);
  else algo::mergeSort(rows, cmp);
  return rows;
}

VisaDetail CatalogService::visaDetail(int visaId) {
  auto lease = pool_.acquire();
  auto visa = repo::visaById(lease.conn(), visaId);
  if (!visa) throw ApiError(404, "VISA_NOT_FOUND", "Visa not found");
  VisaDetail d;
  d.visa = *visa;
  d.documents = repo::requiredDocs(lease.conn(), visaId);
  return d;
}
