#pragma once

#include <string>
#include <queue>
#include <unordered_set>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>

#include "db.hpp"
#include "indexer.hpp"

struct PageJob {
    std::string url;
    int depth = 1;
};

class SpiderCrawler {
public:
    SpiderCrawler(Database& db, int maxDepth, size_t threadsCount = 4);
    ~SpiderCrawler();

    void start(const std::string& startUrl);

private:
    void worker();
    void pushUrl(const std::string& url, int depth);

    Database& db_;
    TextIndexer indexer_;
    int maxDepth_;
    size_t threadsCount_;

    std::queue<PageJob> tasks_;
    std::unordered_set<std::string> seenUrls_;
    std::mutex mtx_;
    std::condition_variable cv_;

    size_t inProgress_ = 0;
    bool finished_ = false;
    std::vector<std::thread> pool_;
};
