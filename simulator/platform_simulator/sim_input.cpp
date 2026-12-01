// ABOUTME: ncurses keyboard input for the simulator
// ABOUTME: Maps key presses to InputEvent values and signals clean quit without exit()
#include "sim_input.h"
#include <cstring>

namespace bindicator {

SimInput::SimInput() {}

void SimInput::initScreen() {
    std::lock_guard<std::mutex> lock(displayMutex_);

    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    int matrixWidth = 22;
    int inputHeight = 3;

    consoleWin_ = newwin(rows - inputHeight, cols - matrixWidth, 0, matrixWidth);
    inputWin_ = newwin(inputHeight, cols, rows - inputHeight, 0);

    box(consoleWin_, 0, 0);
    mvwprintw(consoleWin_, 0, 2, " Console Output ");

    box(inputWin_, 0, 0);
    mvwprintw(inputWin_, 0, 2,
              " Input: [b]=short press [l]=long press [ENTER]=command [q]=quit ");

    wrefresh(consoleWin_);
    wrefresh(inputWin_);
}

void SimInput::cleanupScreen() {
    std::lock_guard<std::mutex> lock(displayMutex_);
    if (consoleWin_) { delwin(consoleWin_); consoleWin_ = nullptr; }
    if (inputWin_)   { delwin(inputWin_);   inputWin_ = nullptr;   }
}

InputEvent SimInput::poll() {
    std::lock_guard<std::mutex> lock(inputMutex_);
    InputEvent e = pendingEvent_;
    pendingEvent_ = InputEvent::NONE;
    return e;
}

void SimInput::handleInput() {
    int ch = getch();
    if (ch == ERR) return;

    std::lock_guard<std::mutex> lock(inputMutex_);

    if ((ch == 'q' || ch == 'Q') && inputBuffer_.empty()) {
        quitRequested_ = true;
        return;
    }

    if (ch == 'b' && inputBuffer_.empty()) {
        pendingEvent_ = InputEvent::SHORT_PRESS;
        printConsole("[SIM] Button short press");
    } else if ((ch == 'l' || ch == 'L') && inputBuffer_.empty()) {
        pendingEvent_ = InputEvent::LONG_PRESS;
        printConsole("[SIM] Button long press");
    } else if (ch == '\n' || ch == KEY_ENTER || ch == 10 || ch == 13) {
        if (!inputBuffer_.empty()) {
            commandQueue_.push(inputBuffer_);
            printConsole(("> " + inputBuffer_).c_str());
            inputBuffer_.clear();
        }
    } else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
        if (!inputBuffer_.empty()) {
            inputBuffer_.pop_back();
        }
    } else if (ch >= 32 && ch < 127) {
        inputBuffer_ += static_cast<char>(ch);
    }

    std::lock_guard<std::mutex> displayLock(displayMutex_);
    if (inputWin_) {
        wmove(inputWin_, 1, 1);
        wclrtoeol(inputWin_);
        mvwprintw(inputWin_, 1, 1, "> %s", inputBuffer_.c_str());
        box(inputWin_, 0, 0);
        mvwprintw(inputWin_, 0, 2,
                  " Input: [b]=short press [l]=long press [ENTER]=command [q]=quit ");
        wrefresh(inputWin_);
    }
}

void SimInput::printConsole(const char* text) {
    std::lock_guard<std::mutex> lock(displayMutex_);
    if (!consoleWin_) return;

    int rows, cols;
    getmaxyx(consoleWin_, rows, cols);

    int maxLines = rows - 2;
    if (maxLines <= 0) return;
    int currentLine = (consoleLine_ % maxLines) + 1;

    wmove(consoleWin_, currentLine, 1);
    wclrtoeol(consoleWin_);

    int maxWidth = cols - 3;
    if (maxWidth > 0) {
        char buffer[1024];
        strncpy(buffer, text, sizeof(buffer) - 1);
        buffer[sizeof(buffer) - 1] = '\0';
        if (static_cast<int>(strlen(buffer)) > maxWidth) {
            buffer[maxWidth] = '\0';
        }
        mvwprintw(consoleWin_, currentLine, 1, "%s", buffer);
    }

    box(consoleWin_, 0, 0);
    mvwprintw(consoleWin_, 0, 2, " Console Output ");
    wrefresh(consoleWin_);

    consoleLine_++;
}

}  // namespace bindicator
