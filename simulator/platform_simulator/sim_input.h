// ABOUTME: Simulator keyboard input mapped to button presses
// ABOUTME: 'b' = SHORT_PRESS, 'l' = LONG_PRESS; ported from ncurses_display input
#pragma once

#include <ncurses.h>
#include <mutex>
#include <string>
#include <queue>
#include "platform/input.h"

class SimInput : public Input {
public:
    SimInput();

    InputEvent poll() override;

    // ncurses lifecycle — called from main loop
    void initScreen();
    void cleanupScreen();

    // Process ncurses keyboard — call from main loop before poll()
    void handleInput();

    // Console window for log output
    WINDOW* consoleWindow() const { return consoleWin_; }
    WINDOW* inputWindow() const { return inputWin_; }

    // Print to the console panel
    void printConsole(const char* text);

private:
    WINDOW* consoleWin_ = nullptr;
    WINDOW* inputWin_ = nullptr;
    std::mutex inputMutex_;
    std::mutex displayMutex_;

    InputEvent pendingEvent_ = InputEvent::NONE;

    // Serial command buffer for typed input
    std::string inputBuffer_;
    std::queue<std::string> commandQueue_;
};
