

#pragma once

#include <string>
#include <cstdint>

struct AppConfig {
    std::string dbHost;
    uint16_t dbPort = 5432;
    std::string dbName;
    std::string dbUser;
    std::string dbPassword;

    std::string startUrl;
    int recursionDepth = 1;

    uint16_t serverPort = 8080;

    std::string makeConnString() const;
};

AppConfig loadConfig(const std::string& path);
