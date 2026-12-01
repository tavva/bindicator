// ABOUTME: Simulator keyboard input mapped to button presses
// ABOUTME: 'b' = SHORT_PRESS, 'l' = LONG_PRESS, 'q' = clean shutdown
#pragma once

#include <ncurses.h>
#include <mutex>
#include <string>
#include <queue>
#include "src/platform/input.h"

namespace bindicator {

class SimInput : public Input {
public:
    SimInput();

    InputEvent poll() override;

    void initScreen();
    void cleanupScreen();
    void handleInput();
    bool quitRequested() const { return quitRequested_; }

    WINDOW* consoleWindow() const { return consoleWin_; }
    WINDOW* inputWindow() const { return inputWin_; }

    void printConsole(const char* text);

private:
    WINDOW* consoleWin_ = nullptr;
    WINDOW* inputWin_ = nullptr;
    std::mutex inputMutex_;
    std::mutex displayMutex_;

    InputEvent pendingEvent_ = InputEvent::NONE;
    bool quitRequested_ = false;
    int consoleLine_ = 0;

    std::string inputBuffer_;
    std::queue<std::string> commandQueue_;
};

}  // namespace bindicator
