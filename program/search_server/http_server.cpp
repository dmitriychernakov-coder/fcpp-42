#include "http_server.hpp"

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/locale.hpp>
#include <boost/locale/encoding_utf.hpp>

#include <iostream>
#include <sstream>
#include <thread>
#include <unordered_set>
#include <cctype>
#include <cstdlib>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

SearchHttpServer::SearchHttpServer(Database& db, uint16_t port)
    : db_(db), port_(port) {
    boost::locale::generator gen;
    loc_ = gen("en_US.UTF-8");
}

std::string SearchHttpServer::decodeUrl(const std::string& encoded) {
    std::string out;
    out.reserve(encoded.size());

    for (size_t i = 0; i < encoded.size(); ++i) {
        if (encoded[i] == '+') {
            out += ' ';
        } else if (encoded[i] == '%' && i + 2 < encoded.size()) {
            std::string hex = encoded.substr(i + 1, 2);
            char* endPtr = nullptr;
            long code = std::strtol(hex.c_str(), &endPtr, 16);
            if (endPtr == hex.c_str() + 2) {
                out += static_cast<char>(code);
                i += 2;
            } else {
                out += encoded[i];
            }
        } else {
            out += encoded[i];
        }
    }

    return out;
}

std::string SearchHttpServer::escapeHtml(const std::string& raw) {
    std::string escaped;
    escaped.reserve(raw.size());

    for (char c : raw) {
        switch (c) {
            case '&':  escaped += "&amp;";  break;
            case '<':  escaped += "&lt;";   break;
            case '>':  escaped += "&gt;";   break;
            case '"':  escaped += "&quot;"; break;
            case '\'': escaped += "&#39;";  break;
            default:   escaped += c;        break;
        }
    }

    return escaped;
}

std::vector<std::string> SearchHttpServer::extractQueryWords(const std::string& body) const {
    std::string rawVal;
    std::istringstream form(body);
    std::string kv;

    while (std::getline(form, kv, '&')) {
        if (kv.starts_with("query=")) {
            rawVal = kv.substr(6);
            break;
        }
    }

    std::string text = boost::locale::to_lower(decodeUrl(rawVal), loc_);
    for (char& c : text) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x80 && !std::isalpha(uc)) {
            c = ' ';
        }
    }

    std::vector<std::string> words;
    std::unordered_set<std::string> used;
    std::istringstream iss(text);
    std::string w;

    while (iss >> w) {
        size_t len = boost::locale::conv::utf_to_utf<char32_t>(w).size();
        if (len >= 3 && len <= 32 && used.insert(w).second) {
            words.push_back(std::move(w));
            if (words.size() == 4) {
                break;
            }
        }
    }

    return words;
}

std::string SearchHttpServer::buildHtml(const std::string& queryText,
                                        const std::vector<SearchItem>* items,
                                        const std::string& errText) {
    std::ostringstream page;
    page << "<!DOCTYPE html>\n"
         << "<html lang=\"ru\">\n<head>\n"
         << "<meta charset=\"UTF-8\">\n"
         << "<title>Поиск</title>\n"
         << "<style>\n"
         << "body { font-family: sans-serif; max-width: 760px; margin: 40px auto; padding: 0 16px; }\n"
         << "form { display: flex; gap: 8px; margin-bottom: 24px; }\n"
         << "input[type=text] { flex: 1; padding: 8px 12px; font-size: 16px; }\n"
         << "button { padding: 8px 18px; font-size: 16px; cursor: pointer; }\n"
         << ".item { margin-bottom: 14px; }\n"
         << ".score { color: #666; font-size: 13px; }\n"
         << ".err { color: #b00020; background: #fdecea; padding: 10px; border-radius: 4px; }\n"
         << "</style>\n</head>\n<body>\n"
         << "<h2>Поисковая система</h2>\n"
         << "<form method=\"POST\" action=\"/\">\n"
         << "<input type=\"text\" name=\"query\" placeholder=\"Введите запрос...\" value=\""
         << escapeHtml(queryText) << "\" required>\n"
         << "<button type=\"submit\">Найти</button>\n"
         << "</form>\n";

    if (!errText.empty()) {
        page << "<div class=\"err\">Ошибка: " << escapeHtml(errText) << "</div>\n";
    } else if (items != nullptr) {
        if (items->empty()) {
            page << "<p>По запросу ничего не найдено.</p>\n";
        } else {
            page << "<p>Найдено страниц: " << items->size() << "</p>\n";
            for (const auto& item : *items) {
                page << "<div class=\"item\">"
                     << "<a href=\"" << escapeHtml(item.url) << "\" target=\"_blank\">"
                     << escapeHtml(item.url) << "</a>"
                     << "<div class=\"score\">Совпадений: " << item.score << "</div>"
                     << "</div>\n";
            }
        }
    }

    page << "</body>\n</html>";
    return page.str();
}

void SearchHttpServer::listenAndServe() {
    net::io_context ioc{1};
    tcp::acceptor acceptor{ioc, {net::ip::make_address("0.0.0.0"), port_}};

    std::cout << "Search server on http://localhost:" << port_ << "\n";

    while (true) {
        tcp::socket sock{ioc};
        acceptor.accept(sock);

        std::thread([this, s = std::move(sock)]() mutable {
            try {
                beast::flat_buffer buf;
                http::request<http::string_body> req;
                http::read(s, buf, req);

                http::response<http::string_body> res;
                res.version(req.version());
                res.set(http::field::server, "CppSearch/1.0");
                res.set(http::field::content_type, "text/html; charset=utf-8");
                res.keep_alive(false);

                if (req.method() == http::verb::get) {
                    res.result(http::status::ok);
                    res.body() = buildHtml();
                } else if (req.method() == http::verb::post) {
                    try {
                        std::string displayQuery;
                        if (req.body().starts_with("query=")) {
                            displayQuery = decodeUrl(req.body().substr(6));
                        }

                        auto words = extractQueryWords(req.body());
                        std::vector<SearchItem> found;
                        if (!words.empty()) {
                            found = db_.findDocuments(words, 10);
                        }

                        res.result(http::status::ok);
                        res.body() = buildHtml(displayQuery, &found);
                    } catch (const std::exception& ex) {
                        res.result(http::status::internal_server_error);
                        res.body() = buildHtml("", nullptr, ex.what());
                    }
                } else {
                    res.result(http::status::method_not_allowed);
                    res.body() = buildHtml("", nullptr, "Method not allowed");
                }

                res.prepare_payload();
                http::write(s, res);

                beast::error_code ec;
                s.shutdown(tcp::socket::shutdown_send, ec);
            } catch (const std::exception& ex) {
                std::cerr << "[client error] " << ex.what() << "\n";
            }
        }).detach();
    }
}
