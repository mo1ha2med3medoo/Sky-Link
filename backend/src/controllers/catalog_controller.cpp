#include "controllers/controllers.hpp"
#include "controllers/http_utils.hpp"
#include "models/json_io.hpp"

void registerCatalogRoutes(App& app, AppContext& ctx) {
  CROW_ROUTE(app, "/countries").methods("GET"_method)([&ctx](const crow::request&) {
    return guarded([&] {
      nlohmann::json arr = nlohmann::json::array();
      for (const Country& c : ctx.catalog.snapshot()->countries) arr.push_back(jsonio::countryJson(c));
      return jsonResponse(200, arr);
    });
  });

  // Prefix / keyword search over English and Arabic names ("sau", "السع", "arab").
  CROW_ROUTE(app, "/countries/search").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      const std::string q = queryString(req, "q");
      if (q.empty() || q.size() > 100) badQuery("q", "q is required (max 100 characters)");
      const int limit = queryInt(req, "limit", false, 1, 50).value_or(10);
      nlohmann::json arr = nlohmann::json::array();
      for (const Country& c : ctx.catalog.searchCountries(q, static_cast<std::size_t>(limit))) arr.push_back(jsonio::countryJson(c));
      return jsonResponse(200, arr);
    });
  });

  CROW_ROUTE(app, "/visa-types").methods("GET"_method)([&ctx](const crow::request&) {
    return guarded([&] {
      nlohmann::json arr = nlohmann::json::array();
      for (const VisaType& t : ctx.catalog.snapshot()->visaTypes) arr.push_back(jsonio::visaTypeJson(t));
      return jsonResponse(200, arr);
    });
  });

  CROW_ROUTE(app, "/cities").methods("GET"_method)([&ctx](const crow::request&) {
    return guarded([&] {
      nlohmann::json arr = nlohmann::json::array();
      for (const City& c : ctx.catalog.snapshot()->cities) arr.push_back(jsonio::cityJson(c));
      return jsonResponse(200, arr);
    });
  });

  CROW_ROUTE(app, "/centers").methods("GET"_method)([&ctx](const crow::request&) {
    return guarded([&] {
      nlohmann::json arr = nlohmann::json::array();
      for (const Center& c : ctx.catalog.snapshot()->centers) arr.push_back(jsonio::centerJson(c));
      return jsonResponse(200, arr);
    });
  });

  CROW_ROUTE(app, "/visas").methods("GET"_method)([&ctx](const crow::request& req) {
    return guarded([&] {
      VisaSearch s;
      s.country = queryString(req, "country");
      s.type = queryString(req, "type");
      s.q = queryString(req, "q");
      if (s.q.size() > 100) badQuery("q", "q is too long");
      if (!queryString(req, "sortBy").empty()) s.sortBy = queryString(req, "sortBy");
      if (!queryString(req, "order").empty()) s.order = queryString(req, "order");
      if (!queryString(req, "algorithm").empty()) s.algorithm = queryString(req, "algorithm");
      s.maxFee = queryNumber(req, "maxFee");
      s.maxProcessingDays = queryInt(req, "maxProcessingDays", false, 0, 3650);
      nlohmann::json arr = nlohmann::json::array();
      const auto rows = ctx.catalog.searchVisas(s);
      for (const VisaRow& v : rows) arr.push_back(jsonio::visaJson(v));
      nlohmann::json j;
      j["count"] = rows.size();
      j["sortBy"] = s.sortBy;
      j["order"] = s.order;
      j["algorithm"] = s.algorithm;
      j["visas"] = arr;
      return jsonResponse(200, j);
    });
  });

  CROW_ROUTE(app, "/visas/<int>").methods("GET"_method)([&ctx](const crow::request&, int id) {
    return guarded([&] {
      const VisaDetail d = ctx.catalog.visaDetail(id);
      nlohmann::json j = jsonio::visaJson(d.visa);
      nlohmann::json docs = nlohmann::json::array();
      for (const RequiredDoc& doc : d.documents) docs.push_back(jsonio::docJson(doc));
      j["requiredDocuments"] = docs;
      return jsonResponse(200, j);
    });
  });
}
