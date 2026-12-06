
#pragma once

#include <string>
#include <vector>

struct UrlParts {
    std::string scheme;
    std::string host;
    std::string port;
    std::string path;
};


class HttpClient {
public:
    static std::string downloadPage(const std::string& url, int redirectsLeft = 5);
    static std::vector<std::string> collectLinks(const std::string& html, const std::string& baseUrl);
    static UrlParts splitUrl(const std::string& url);

private:
    static std::string getHttp(const UrlParts& u, std::string& location, int& status, std::string& contentType);
    static std::string getHttps(const UrlParts& u, std::string& location, int& status, std::string& contentType);
    static std::string toAbsoluteUrl(const std::string& baseUrl, const std::string& href);
};
