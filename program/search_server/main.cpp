#include <iostream>
#include "config.hpp"
#include "db.hpp"
#include "http_server.hpp"

int main() {
    try {
        AppConfig cfg = loadConfig("config.ini");
        Database db(cfg.makeConnString());

        SearchHttpServer server(db, cfg.serverPort);
        server.listenAndServe();

    } catch (const std::exception& ex) {
        std::cerr << "Server error: " << ex.what() << std::endl;
        return 1;
    }

    return 0;
}
