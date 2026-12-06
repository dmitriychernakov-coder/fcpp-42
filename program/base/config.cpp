
#include "config.hpp"

#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>
#include <stdexcept>

namespace pt = boost::property_tree;

std::string AppConfig::makeConnString() const {
    return "host=" + dbHost +
           " port=" + std::to_string(dbPort) +
           " dbname=" + dbName +
           " user=" + dbUser +
           " password=" + dbPassword;
}

AppConfig loadConfig(const std::string& path) {
    pt::ptree tree;
    try {
        pt::read_ini(path, tree);
    } catch (const std::exception& ex) {
        throw std::runtime_error("Failed to read config file '" + path + "': " + ex.what());
    }

    AppConfig cfg;
    try {
        cfg.dbHost = tree.get<std::string>("database.host");
        cfg.dbPort = tree.get<uint16_t>("database.port");
        cfg.dbName = tree.get<std::string>("database.dbname");
        cfg.dbUser = tree.get<std::string>("database.user");
        cfg.dbPassword = tree.get<std::string>("database.password");

        cfg.startUrl = tree.get<std::string>("spider.start_url");
        cfg.recursionDepth = tree.get<int>("spider.recursion_depth");

        cfg.serverPort = tree.get<uint16_t>("server.port");
    } catch (const std::exception& ex) {
        throw std::runtime_error("Error config parameter: " + std::string(ex.what()));
    }

    if (cfg.recursionDepth < 1) {
        throw std::invalid_argument("Error recursion must  >= 1");
    }
    if (cfg.startUrl.empty()) {
        throw std::invalid_argument("Error start url cannot be empty");
    }

    return cfg;
}
