#include "indexer.hpp"

#include <boost/locale.hpp>
#include <boost/locale/encoding_utf.hpp>
#include <regex>
#include <sstream>
#include <cctype>


TextIndexer::TextIndexer() {
    boost::locale::generator gen;
    loc_ = gen("en_US.UTF-8");
}

std::string TextIndexer::removeTags(const std::string& html) {
    //static const std::regex scriptsRe(R"(<(script|style)\b[^>]*>[\s\S]*?<\/\1>)", std::regex::icase);
    static const std::regex scriptsRe(R"(<(script|style)\b[^>]*>[\s\S]*?</\1>)", std::regex::icase);

    static const std::regex commentsRe(R"(<!--[\s\S]*?-->)");
    static const std::regex tagsRe(R"(<[^>]*>)");
    static const std::regex entitiesRe(R"(&[a-zA-Z0-9#]+;)");

    std::string res = std::regex_replace(html, scriptsRe, " ");
    res = std::regex_replace(res, commentsRe, " ");
    res = std::regex_replace(res, tagsRe, " ");
    return std::regex_replace(res, entitiesRe, " ");
}

size_t TextIndexer::countUtf8Chars(const std::string& str) {

    return boost::locale::conv::utf_to_utf<char32_t>(str).size();
}

std::unordered_map<std::string, int> TextIndexer::processHtml(const std::string& html) const {
    std::string text = removeTags(html);
    text = boost::locale::to_lower(text, loc_);

    for (char& c : text) 
	{
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x80 && !std::isalpha(uc)) {
            c = ' ';
        }
    }

    std::unordered_map<std::string, int> freqMap;
    std::istringstream iss(text);
    std::string word;

    while (iss >> word) {
        size_t len = countUtf8Chars(word);
        if (len >= 3 && len <= 32) {
            ++freqMap[word];
        }
    }

    return freqMap;
}
