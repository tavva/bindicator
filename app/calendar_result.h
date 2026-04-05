// ABOUTME: Result posted by the calendar task to the main loop
// ABOUTME: Carries either a list of due bins or an error flag
#pragma once

#include "bin_type.h"
#include <vector>

struct CalendarResult {
    bool success;
    std::vector<BinType> dueBins;
};
