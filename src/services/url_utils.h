// ABOUTME: URL percent-encoding and decoding helpers
// ABOUTME: Used for OAuth form payloads, query parameters, and calendar IDs
#pragma once
#ifndef BINDICATOR_SRC_SERVICES_URL_UTILS_H
#define BINDICATOR_SRC_SERVICES_URL_UTILS_H

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace bindicator {
namespace url_utils {

inline std::string encode(const std::string& value) {
    std::string encoded;
    encoded.reserve(value.size() * 3 / 2);
    char hex[4];
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded += static_cast<char>(c);
        } else {
            std::snprintf(hex, sizeof(hex), "%%%02X", static_cast<unsigned int>(c));
            encoded += hex;
        }
    }
    return encoded;
}

inline std::string decode(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] == '%' && i + 2 < value.size() &&
            std::isxdigit(static_cast<unsigned char>(value[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(value[i + 2]))) {
            char hex[3] = {value[i + 1], value[i + 2], '\0'};
            out += static_cast<char>(std::strtol(hex, nullptr, 16));
            i += 2;
        } else if (value[i] == '+') {
            out += ' ';
        } else {
            out += value[i];
        }
    }
    return out;
}

}  // namespace url_utils
}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_URL_UTILS_H
