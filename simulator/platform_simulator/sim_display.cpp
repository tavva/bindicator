// ABOUTME: ncurses display rendering an 8x8 LED matrix in the terminal
// ABOUTME: Ported from ncurses_display.cpp with per-instance state
#include "sim_display.h"

SimDisplay::SimDisplay() {}

SimDisplay::~SimDisplay() {
    cleanupScreen();
}

void SimDisplay::initScreen() {
    std::lock_guard<std::mutex> lock(mutex_);

    // Colour pairs for the matrix
    init_pair(1, COLOR_BLACK, COLOR_BLACK);
    init_pair(2, COLOR_RED, COLOR_RED);
    init_pair(3, COLOR_GREEN, COLOR_GREEN);
    init_pair(4, COLOR_BLUE, COLOR_BLUE);
    init_pair(5, COLOR_YELLOW, COLOR_YELLOW);
    init_pair(6, COLOR_CYAN, COLOR_CYAN);
    init_pair(7, COLOR_MAGENTA, COLOR_MAGENTA);
    init_pair(8, COLOR_WHITE, COLOR_WHITE);

    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    (void)cols;

    int matrixWidth = 22;  // 8*2 pixels + borders + padding
    int inputHeight = 3;
    matrixWin_ = newwin(rows - inputHeight, matrixWidth, 0, 0);

    box(matrixWin_, 0, 0);
    mvwprintw(matrixWin_, 0, 2, " LED Matrix ");
    wrefresh(matrixWin_);
}

void SimDisplay::cleanupScreen() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (matrixWin_) {
        delwin(matrixWin_);
        matrixWin_ = nullptr;
    }
}

void SimDisplay::setPixel(uint8_t x, uint8_t y, Colour colour) {
    if (x >= MATRIX_WIDTH || y >= MATRIX_HEIGHT) return;
    std::lock_guard<std::mutex> lock(mutex_);
    pixels_[y][x] = colour;
}

void SimDisplay::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (int y = 0; y < MATRIX_HEIGHT; y++) {
        for (int x = 0; x < MATRIX_WIDTH; x++) {
            pixels_[y][x] = Colour(0, 0, 0);
        }
    }
}

void SimDisplay::show() {
    if (!matrixWin_) return;
    std::lock_guard<std::mutex> lock(mutex_);

    for (int y = 0; y < MATRIX_HEIGHT; y++) {
        wmove(matrixWin_, y + 2, 3);
        for (int x = 0; x < MATRIX_WIDTH; x++) {
            int pair = mapColourPair(pixels_[y][x]);
            wattron(matrixWin_, COLOR_PAIR(pair));
            waddstr(matrixWin_, "  ");
            wattroff(matrixWin_, COLOR_PAIR(pair));
        }
    }

    box(matrixWin_, 0, 0);
    mvwprintw(matrixWin_, 0, 2, " LED Matrix ");
    wrefresh(matrixWin_);
}

void SimDisplay::setBrightness(uint8_t level) {
    brightness_ = level;
}

uint8_t SimDisplay::width() const { return MATRIX_WIDTH; }
uint8_t SimDisplay::height() const { return MATRIX_HEIGHT; }

int SimDisplay::mapColourPair(Colour c) const {
    uint8_t r = c.r, g = c.g, b = c.b;
    if (r == 0 && g == 0 && b == 0) return 1;

    int maxCh = (r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b);
    if (maxCh < 30) return 1;

    if (r == g && g == b)          return 8; // white/grey
    if (r > 10 && g > 10 && b < 10) return 5; // yellow
    if (r < 10 && g > 10 && b > 10) return 6; // cyan
    if (r > 10 && g < 10 && b > 10) return 7; // magenta
    if (r > g && r > b)            return 2; // red
    if (g > r && g > b)            return 3; // green
    if (b > r && b > g)            return 4; // blue
    return 8;
}
