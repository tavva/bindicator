// ABOUTME: Data class for a type of bin (name, calendar pattern, display colour)
// ABOUTME: Configured by users, matched against calendar event titles
#pragma once

#include <string>
#include "colour.h"

struct BinType {
    std::string name;       // "recycling", "rubbish", "garden waste"
    std::string pattern;    // "(recycling)" — matched against event titles
    Colour colour;          // display colour on the LED matrix

    bool operator==(const BinType& other) const {
        return name == other.name && pattern == other.pattern && colour == other.colour;
    }
};
