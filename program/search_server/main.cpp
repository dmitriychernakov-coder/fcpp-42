#include <iostream>
#include "config.hpp"
#include "db.hpp"
#include "http_server.hpp"

int main(int argc, char* argv[]) {
    try {
        AppConfig cfg = loadConfig("config.ini");
        Database db(cfg.makeConnString());

		 db.createTables();
		 
		 for (int i = 1; i < argc; ++i) {
			 std::string arg = argv[i];
            if (arg == "--clean" || arg == "--clear") {
                db.cleanTables();
                std::cout << "Database clean\n";
                break;
            }
        }

        SearchHttpServer server(db, cfg.serverPort);
        server.listenAndServe();

    } catch (const std::exception& ex) {
        std::cerr << "Server error: " << ex.what() << std::endl;
        return 1;
    }

    return 0;
}
