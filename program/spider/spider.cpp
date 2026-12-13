#include <iostream>
#include <string>
#include "config.hpp"
#include "db.hpp"
#include "crawler.hpp"

int main(int argc, char* argv[]) {
    try {
        AppConfig cfg = loadConfig("config.ini");
        Database db(cfg.makeConnString());
        db.createTables();

	for (int i = 1; i < argc; ++i) {
    	std::string arg = argv[i];
    	if (arg == "--clean" || arg == "--clear") {
            db.cleanTables();
            std::cout << "Database clean.\n";
			 return 0;
        }
	}
        std::cout << "Starting: " << cfg.startUrl
                  << " (max depth: " << cfg.recursionDepth << ")\n";

        SpiderCrawler crawler(db, cfg.recursionDepth, 4);
        crawler.start(cfg.startUrl);

        std::cout << "Search finish\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << std::endl;
        return 1;
    }

    return 0;
}
