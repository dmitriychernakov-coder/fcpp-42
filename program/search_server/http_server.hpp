#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <locale>
#include "db.hpp"

class SearchHttpServer {
public:
    SearchHttpServer(Database& db, uint16_t port);

    void listenAndServe();

private:
    Database& db_;
    uint16_t port_;
    std::locale loc_;

    std::vector<std::string> extractQueryWords(const std::string& body) const;

    static std::string decodeUrl(const std::string& encoded);
    static std::string escapeHtml(const std::string& raw);
    static std::string buildHtml(const std::string& queryText = "",
                                 const std::vector<SearchItem>* items = nullptr,
                                 const std::string& errText = "");
};
