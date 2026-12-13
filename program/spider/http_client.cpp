#include "http_client.hpp"

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/error.hpp>
#include <boost/asio/ssl/stream.hpp>

#include <regex>
#include <stdexcept>
#include <unordered_set>
#include <algorithm>
#include <chrono>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
namespace ssl = net::ssl;
using tcp = net::ip::tcp;


UrlParts HttpClient::splitUrl(const std::string& url) {
    //static const std::regex re(R"(^(https?):\/\/([^\/:]+)(?::(\d+))?(\/.*)?$)", std::regex::icase);
	static const std::regex re(R"(^(https?)://([^/:]+)(?::(\d+))?(/.*)?$)", std::regex::icase);

    std::smatch m;
    if (!std::regex_match(url, m, re)) {
        throw std::invalid_argument("Bad URL: " + url);
    }

    UrlParts parts;
    parts.scheme = m[1].str();
    std::transform(parts.scheme.begin(), parts.scheme.end(), parts.scheme.begin(), ::tolower);
    parts.host = m[2].str();
    parts.port = m[3].matched ? m[3].str() : (parts.scheme == "https" ? "443" : "80");
    parts.path = m[4].matched ? m[4].str() : "/";

    auto hashPos = parts.path.find('#');
    if (hashPos != std::string::npos) {
        parts.path.erase(hashPos);
    }
    if (parts.path.empty()) {
        parts.path = "/";
    }

    return parts;
}

std::string HttpClient::getHttp(const UrlParts& u, std::string& location, int& status, std::string& contentType) {
    net::io_context ioc;
    tcp::resolver resolver(ioc);
    beast::tcp_stream stream(ioc);

    auto endpoints = resolver.resolve(u.host, u.port);
    stream.expires_after(std::chrono::seconds(15));
    stream.connect(endpoints);

    http::request<http::string_body> req{http::verb::get, u.path, 11};
    req.set(http::field::host, u.host);
    req.set(http::field::user_agent, "SearchSpider/1.0");
    req.set(http::field::connection, "close");

    http::write(stream, req);

    beast::flat_buffer buf;
    http::response<http::string_body> res;
    http::read(stream, buf, res);

    status = res.result_int();
    if (auto it = res.find(http::field::location); it != res.end()) {
        location = std::string(it->value());
    }
    if (auto it = res.find(http::field::content_type); it != res.end()) {
        contentType = std::string(it->value());
    }

    beast::error_code ec;
    stream.socket().shutdown(tcp::socket::shutdown_both, ec);

    return res.body();
}

std::string HttpClient::getHttps(const UrlParts& u, std::string& location, int& status, std::string& contentType) {
    net::io_context ioc;
    ssl::context ctx(ssl::context::tlsv12_client);
    ctx.set_verify_mode(ssl::verify_none);

    tcp::resolver resolver(ioc);
    ssl::stream<beast::tcp_stream> stream(ioc, ctx);

    if (!SSL_set_tlsext_host_name(stream.native_handle(), u.host.c_str())) {
        beast::error_code ec{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()};
        throw beast::system_error{ec};
    }

    auto endpoints = resolver.resolve(u.host, u.port);
    beast::get_lowest_layer(stream).expires_after(std::chrono::seconds(15));
    beast::get_lowest_layer(stream).connect(endpoints);
    stream.handshake(ssl::stream_base::client);

    http::request<http::string_body> req{http::verb::get, u.path, 11};
    req.set(http::field::host, u.host);
    req.set(http::field::user_agent, "SearchSpider/1.0");
    req.set(http::field::connection, "close");

    http::write(stream, req);

    beast::flat_buffer buf;
    http::response<http::string_body> res;
    http::read(stream, buf, res);

    status = res.result_int();
    if (auto it = res.find(http::field::location); it != res.end()) {
        location = std::string(it->value());
    }
    if (auto it = res.find(http::field::content_type); it != res.end()) {
        contentType = std::string(it->value());
    }

    beast::error_code ec;
    stream.shutdown(ec);

    return res.body();
}

std::string HttpClient::downloadPage(const std::string& url, int redirectsLeft) {
    std::string current = url;

    for (int step = 0; step <= redirectsLeft; ++step) {
        UrlParts u = splitUrl(current);
        std::string location;
        std::string contentType;
        int status = 0;

        std::string body = (u.scheme == "https")
            ? getHttps(u, location, status, contentType)
            : getHttp(u, location, status, contentType);

        if (status >= 300 && status < 400 && !location.empty()) {
            current = toAbsoluteUrl(current, location);
            continue;
        }

        if (status != 200) {
            throw std::runtime_error("HTTP " + std::to_string(status) + " for " + current);
        }

        if (!contentType.empty() && contentType.find("text/html") == std::string::npos) {
            return {};
        }

        return body;
    }

    throw std::runtime_error("Error many redirect  " + url);
}

std::string HttpClient::toAbsoluteUrl(const std::string& baseUrl, const std::string& href) {
    if (href.empty() || href[0] == '#') {
        return {};
    }
    if (href.starts_with("mailto:") || href.starts_with("javascript:") || href.starts_with("tel:")) {
        return {};
    }

    UrlParts base = splitUrl(baseUrl);
    bool defaultPort = (base.scheme == "http" && base.port == "80") ||
                       (base.scheme == "https" && base.port == "443");
    std::string origin = base.scheme + "://" + base.host + (defaultPort ? "" : ":" + base.port);

    std::string full;
    if (href.starts_with("http://") || href.starts_with("https://")) {
        full = href;
    } else if (href.starts_with("//")) {
        full = base.scheme + ":" + href;
    } else if (href[0] == '/') {
        full = origin + href;
    } else {
        auto slashPos = base.path.find_last_of('/');
        std::string dir = (slashPos != std::string::npos) ? base.path.substr(0, slashPos + 1) : "/";
        full = origin + dir + href;
    }

    auto hashPos = full.find('#');
    if (hashPos != std::string::npos) {
        full.erase(hashPos);
    }

    return full;
}

std::vector<std::string> HttpClient::collectLinks(const std::string& html, const std::string& baseUrl) {
    static const std::regex linkRe(R"(<a\s+[^>]*href\s*=\s*["']([^"']+)["'])", std::regex::icase);
    static const std::regex mediaRe(R"(\.(jpg|jpeg|png|gif|svg|webp|pdf|zip|tar|gz|mp3|mp4|css|js|ico)(\?.*)?$)", std::regex::icase);

    std::vector<std::string> links;
    std::unordered_set<std::string> unique;

    for (std::sregex_iterator it(html.begin(), html.end(), linkRe), end; it != end; ++it) {
        std::string absUrl = toAbsoluteUrl(baseUrl, (*it)[1].str());
        if (absUrl.empty() || std::regex_search(absUrl, mediaRe)) {
            continue;
        }
        if (unique.insert(absUrl).second) {
            links.push_back(std::move(absUrl));
        }
    }


    return links;
}
