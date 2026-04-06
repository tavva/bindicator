// ABOUTME: Simulator logging to stderr or the ncurses console panel
// ABOUTME: Formatted as [LEVEL] tag: message
#pragma once

#include "platform/log.h"
#include "sim_input.h"

class SimLog : public Log {
public:
    // If a SimInput is provided, log to its console panel; otherwise use stderr
    explicit SimLog(SimInput* input = nullptr);

    void log(LogLevel level, const char* tag, const char* message) override;

    void setConsole(SimInput* input);

private:
    SimInput* input_ = nullptr;

    const char* levelStr(LogLevel level) const;
};
