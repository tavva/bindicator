// ABOUTME: Result posted by the calendar task to the main loop
// ABOUTME: Carries either a list of due bins or an error flag
#pragma once
#ifndef BINDICATOR_SRC_APP_CALENDAR_RESULT_H
#define BINDICATOR_SRC_APP_CALENDAR_RESULT_H

#include "src/app/bin_type.h"
#include <vector>

namespace bindicator {

struct CalendarResult {
    bool success;
    std::vector<BinType> dueBins;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_CALENDAR_RESULT_H
