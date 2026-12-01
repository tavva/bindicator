// ABOUTME: Data class for a type of bin (name, calendar pattern, display colour)
// ABOUTME: Configured by users, matched against calendar event titles
#pragma once
#ifndef BINDICATOR_SRC_APP_BIN_TYPE_H
#define BINDICATOR_SRC_APP_BIN_TYPE_H

#include <string>
#include "src/app/colour.h"

namespace bindicator {

struct BinType {
    std::string name;       // "recycling", "rubbish", "garden waste"
    std::string pattern;    // "(recycling)" — matched against event titles
    Colour colour;          // display colour on the LED matrix

    bool operator==(const BinType& other) const {
        return name == other.name && pattern == other.pattern && colour == other.colour;
    }
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_BIN_TYPE_H
