#include "db.hpp"

#include <pqxx/pqxx>
#include <utility>

Database::Database(std::string connStr)
    : connStr_(std::move(connStr)) {}

void Database::createTables() {
    pqxx::connection conn(connStr_);
    pqxx::work tx(conn);

    tx.exec(
        "CREATE TABLE IF NOT EXISTS documents ("
        "id SERIAL PRIMARY KEY, "
        "url TEXT UNIQUE NOT NULL);"
    );

    tx.exec(
        "CREATE TABLE IF NOT EXISTS words ("
        "id SERIAL PRIMARY KEY, "
        "word VARCHAR(32) UNIQUE NOT NULL);"
    );

    tx.exec(
        "CREATE TABLE IF NOT EXISTS documents_words ("
        "document_id INT NOT NULL REFERENCES documents(id) ON DELETE CASCADE, "
        "word_id INT NOT NULL REFERENCES words(id) ON DELETE CASCADE, "
        "frequency INT NOT NULL, "
        "PRIMARY KEY (document_id, word_id));"
    );

    tx.commit();
}

void Database::savePage(const std::string& url, const std::unordered_map<std::string, int>& words) {
    pqxx::connection conn(connStr_);
    pqxx::work tx(conn);

    auto docRes = tx.exec_params(
        "INSERT INTO documents (url) VALUES ($1) "
        "ON CONFLICT (url) DO UPDATE SET url = EXCLUDED.url "
        "RETURNING id;",
        url
    );
    int docId = docRes[0][0].as<int>();

    tx.exec_params("DELETE FROM documents_words WHERE document_id = $1;", docId);

    for (const auto& [word, freq] : words) {
        auto wordRes = tx.exec_params(
            "INSERT INTO words (word) VALUES ($1) "
            "ON CONFLICT (word) DO UPDATE SET word = EXCLUDED.word "
            "RETURNING id;",
            word
        );
        int wordId = wordRes[0][0].as<int>();

        tx.exec_params(
            "INSERT INTO documents_words (document_id, word_id, frequency) VALUES ($1, $2, $3);",
            docId, wordId, freq
        );
    }

    tx.commit();
}

std::vector<SearchItem> Database::findDocuments(const std::vector<std::string>& terms, int limit) {
    if (terms.empty()) {
        return {};
    }

    pqxx::connection conn(connStr_);
    pqxx::work tx(conn);

    std::string inClause;
    pqxx::params params;
    for (size_t i = 0; i < terms.size(); ++i) {
        if (i > 0) inClause += ", ";
        inClause += "$" + std::to_string(i + 1);
        params.append(terms[i]);
    }

    int countIdx = static_cast<int>(terms.size() + 1);
    int limitIdx = static_cast<int>(terms.size() + 2);
    params.append(static_cast<int>(terms.size()));
    params.append(limit);

 
    std::string query =
        "SELECT d.url, SUM(dw.frequency) AS total_freq "
        "FROM documents d "
        "JOIN documents_words dw ON d.id = dw.document_id "
        "JOIN words w ON w.id = dw.word_id "
        "WHERE w.word IN (" + inClause + ") "
        "GROUP BY d.id, d.url "
        "HAVING COUNT(DISTINCT w.id) = $" + std::to_string(countIdx) + " "
        "ORDER BY total_freq DESC "
        "LIMIT $" + std::to_string(limitIdx) + ";";

    auto rows = tx.exec_params(query, params);
    tx.commit();

    std::vector<SearchItem> items;
    items.reserve(rows.size());
    for (const auto& r : rows) {
        items.push_back({r["url"].as<std::string>(), r["total_freq"].as<int>()});
    }

    return items;
}

void Database::clearTables() {
    pqxx::connection conn(connStr_);
    pqxx::work tx(conn);
    tx.exec("TRUNCATE TABLE documents_words, words, documents RESTART IDENTITY;");
    tx.commit();
}
