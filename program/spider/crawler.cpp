#include "crawler.hpp"
#include "http_client.hpp"

#include <iostream>
#include <algorithm>

SpiderCrawler::SpiderCrawler(Database& db, int maxDepth, size_t threadsCount)
    : db_(db),
      maxDepth_(maxDepth),
      threadsCount_(std::max<size_t>(1, threadsCount)) {}

SpiderCrawler::~SpiderCrawler() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        finished_ = true;
    }
    cv_.notify_all();
    for (auto& t : pool_) {
        if (t.joinable()) {
            t.join();
        }
    }
}

void SpiderCrawler::pushUrl(const std::string& url, int depth) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (seenUrls_.insert(url).second) {
        tasks_.push({url, depth});
        ++inProgress_;
        cv_.notify_one();
    }
}

void SpiderCrawler::start(const std::string& startUrl) {
    pushUrl(startUrl, 1);

    pool_.reserve(threadsCount_);
    for (size_t i = 0; i < threadsCount_; ++i) {
        pool_.emplace_back(&SpiderCrawler::worker, this);
    }

    for (auto& t : pool_) {
        if (t.joinable()) {
            t.join();
        }
    }
    pool_.clear();
}

void SpiderCrawler::worker() {
    while (true) {
        PageJob job;

        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [this]() {
                return finished_ || !tasks_.empty() || inProgress_ == 0;
            });

            if (finished_ || (tasks_.empty() && inProgress_ == 0)) {
                return;
            }

            job = std::move(tasks_.front());
            tasks_.pop();
        }

        try {
            {
                std::lock_guard<std::mutex> logLock(mtx_);
                std::cout << "[depth " << job.depth << "] " << job.url << "\n";
            }

            std::string html = HttpClient::downloadPage(job.url);
            if (!html.empty()) {
                auto words = indexer_.processHtml(html);
                db_.savePage(job.url, words);

                if (job.depth < maxDepth_) {
                    auto links = HttpClient::collectLinks(html, job.url);
                    for (const auto& link : links) {
                        pushUrl(link, job.depth + 1);
                    }
                }
            }
        } catch (const std::exception& ex) {
            std::lock_guard<std::mutex> logLock(mtx_);
            std::cerr << "[skip] " << job.url << " (" << ex.what() << ")\n";
        }

        {
            std::lock_guard<std::mutex> lock(mtx_);
            --inProgress_;
            if (tasks_.empty() && inProgress_ == 0) {
                finished_ = true;
                cv_.notify_all();
            }
        }
    }
}
