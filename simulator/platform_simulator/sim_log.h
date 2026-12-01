// ABOUTME: Simulator logging to stderr or the ncurses console panel
// ABOUTME: Formatted as [LEVEL] tag: message
#pragma once

#include "src/platform/log.h"
#include "sim_input.h"

namespace bindicator {

class SimLog : public Log {
public:
    explicit SimLog(SimInput* input = nullptr);

    void log(LogLevel level, const char* tag, const char* message) override;
    void setConsole(SimInput* input);

private:
    SimInput* input_ = nullptr;

    const char* levelStr(LogLevel level) const;
};

}  // namespace bindicator
