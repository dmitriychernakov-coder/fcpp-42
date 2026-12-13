#pragma once

#include <string>
#include <vector>
#include <unordered_map>

struct SearchItem {
    std::string url;
    int score = 0;
};

class Database {
public:
    explicit Database(std::string connStr);

    void createTables();
    void savePage(const std::string& url, const std::unordered_map<std::string, int>& words);
    std::vector<SearchItem> findDocuments(const std::vector<std::string>& terms, int limit = 10);
	 void cleanTables();


private:
    std::string connStr_;
};
