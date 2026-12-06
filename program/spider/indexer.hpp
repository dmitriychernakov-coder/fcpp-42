#pragma once

#include <string>
#include <unordered_map>
#include <locale>

class TextIndexer {
public:
    TextIndexer();

    std::unordered_map<std::string, int> processHtml(const std::string& html) const;

private:
    std::locale loc_;

    static std::string removeTags(const std::string& html);
    static size_t countUtf8Chars(const std::string& str);
};
