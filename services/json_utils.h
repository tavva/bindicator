// ABOUTME: Minimal JSON extraction helpers for parsing API responses
// ABOUTME: Avoids pulling in a full JSON library for simple key-value extraction
#pragma once

#include <string>
#include <cstdlib>

namespace json {

inline std::string extractString(const std::string& json, const std::string& key,
                                 size_t searchFrom = 0) {
    std::string needle = "\"" + key + "\":\"";
    size_t start = json.find(needle, searchFrom);
    if (start == std::string::npos) return "";
    start += needle.length();
    size_t end = json.find("\"", start);
    if (end == std::string::npos) return "";
    return json.substr(start, end - start);
}

inline int extractInt(const std::string& json, const std::string& key,
                      size_t searchFrom = 0) {
    std::string needle = "\"" + key + "\":";
    size_t start = json.find(needle, searchFrom);
    if (start == std::string::npos) return 0;
    start += needle.length();
    return std::stoi(json.substr(start));
}

}  // namespace json
