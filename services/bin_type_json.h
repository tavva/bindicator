// ABOUTME: JSON serialisation and parsing for BinType vectors
// ABOUTME: Shared by ConfigService (storage) and WebServer (API responses)
#pragma once

#include "app/bin_type.h"
#include "services/json_utils.h"
#include <string>
#include <sstream>
#include <vector>

namespace bin_type_json {

inline std::vector<BinType> parse(const std::string& json) {
    std::vector<BinType> result;
    size_t pos = 0;
    while ((pos = json.find("{", pos)) != std::string::npos) {
        BinType bt;
        bt.name = json::extractString(json, "name", pos);
        bt.pattern = json::extractString(json, "pattern", pos);
        bt.colour = Colour(json::extractInt(json, "r", pos),
                           json::extractInt(json, "g", pos),
                           json::extractInt(json, "b", pos));

        size_t objEnd = json.find("}", pos);
        if (objEnd == std::string::npos) break;
        pos = objEnd + 1;

        if (!bt.name.empty()) result.push_back(bt);
    }
    return result;
}

inline std::string serialise(const std::vector<BinType>& types) {
    std::ostringstream ss;
    ss << "[";
    for (size_t i = 0; i < types.size(); i++) {
        if (i > 0) ss << ",";
        ss << "{\"name\":\"" << types[i].name
           << "\",\"pattern\":\"" << types[i].pattern
           << "\",\"r\":" << (int)types[i].colour.r
           << ",\"g\":" << (int)types[i].colour.g
           << ",\"b\":" << (int)types[i].colour.b << "}";
    }
    ss << "]";
    return ss.str();
}

}  // namespace bin_type_json
