// ABOUTME: JSON serialisation and parsing for BinType vectors via ArduinoJson
// ABOUTME: Shared by ConfigService (storage), Bindicator (state), and WebServer (API)
#pragma once
#ifndef BINDICATOR_SRC_SERVICES_BIN_TYPE_JSON_H
#define BINDICATOR_SRC_SERVICES_BIN_TYPE_JSON_H

#include "src/app/bin_type.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <string>
#include <vector>

namespace bindicator {
namespace bin_type_json {

inline uint8_t clampByte(int v) {
    return static_cast<uint8_t>(std::max(0, std::min(255, v)));
}

inline std::vector<BinType> parse(const std::string& json, bool* ok = nullptr) {
    std::vector<BinType> result;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err || !doc.is<JsonArrayConst>()) {
        if (ok) *ok = false;
        return result;
    }

    for (JsonVariantConst item : doc.as<JsonArrayConst>()) {
        if (!item.is<JsonObjectConst>()) continue;
        const char* name = item["name"] | "";
        const char* pattern = item["pattern"] | "";
        int r = item["r"] | 0;
        int g = item["g"] | 0;
        int b = item["b"] | 0;

        if (name[0] != '\0') {
            BinType bt;
            bt.name = name;
            bt.pattern = pattern;
            bt.colour = Colour(clampByte(r), clampByte(g), clampByte(b));
            result.push_back(bt);
        }
    }

    if (ok) *ok = true;
    return result;
}

inline std::string serialise(const std::vector<BinType>& types) {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const auto& bt : types) {
        JsonObject obj = arr.add<JsonObject>();
        obj["name"] = bt.name;
        obj["pattern"] = bt.pattern;
        obj["r"] = bt.colour.r;
        obj["g"] = bt.colour.g;
        obj["b"] = bt.colour.b;
    }
    std::string out;
    serializeJson(doc, out);
    return out;
}

}  // namespace bin_type_json
}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_BIN_TYPE_JSON_H
