// ABOUTME: Simulator logging that routes to ncurses console or stderr
// ABOUTME: Uses the SimInput console panel when ncurses is active
#include "sim_log.h"
#include <cstdio>

namespace bindicator {

SimLog::SimLog(SimInput* input) : input_(input) {}

void SimLog::log(LogLevel level, const char* tag, const char* message) {
    char buf[512];
    snprintf(buf, sizeof(buf), "[%s] %s: %s", levelStr(level), tag, message);

    if (input_) {
        input_->printConsole(buf);
    } else {
        fprintf(stderr, "%s\n", buf);
    }
}

void SimLog::setConsole(SimInput* input) {
    input_ = input;
}

const char* SimLog::levelStr(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO:  return "INFO";
        case LogLevel::WARN:  return "WARN";
        case LogLevel::ERROR: return "ERROR";
        default:              return "?";
    }
}

}  // namespace bindicator
