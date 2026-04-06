// ABOUTME: Entry point for Bindicator desktop simulator
// ABOUTME: Creates simulator platform objects and runs the App
#include <signal.h>
#include <unistd.h>
#include <ncurses.h>

#include "platform_simulator/sim_display.h"
#include "platform_simulator/sim_network.h"
#include "platform_simulator/sim_http_server.h"
#include "platform_simulator/sim_storage.h"
#include "platform_simulator/sim_input.h"
#include "platform_simulator/sim_clock.h"
#include "platform_simulator/sim_task_runner.h"
#include "platform_simulator/sim_log.h"
#include "platform/mailbox.h"
#include "app/app.h"
#include "app/calendar_result.h"
#include "app/state_change.h"

static volatile bool running = true;

static void signalHandler(int) {
    running = false;
}

int main() {
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // Initialise ncurses
    initscr();
    start_color();
    use_default_colors();
    cbreak();
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);

    // Create platform objects
    SimInput simInput;
    SimLog simLog(&simInput);
    SimDisplay simDisplay;
    SimNetwork simNetwork(simLog);
    SimHttpServer simHttpServer(simLog);
    SimStorage simStorage;
    SimClock simClock;
    SimTaskRunner simTaskRunner;
    Mailbox<CalendarResult> calendarMailbox(4);
    Mailbox<StateChange> renderMailbox(8);

    // Initialise ncurses windows (must happen after initscr)
    simDisplay.initScreen();
    simInput.initScreen();

    simLog.info("Simulator", "Bindicator Simulator starting...");

    // Wire up the App
    App app(simDisplay, simNetwork, simHttpServer, simStorage,
            simInput, simClock, simTaskRunner, simLog,
            calendarMailbox, renderMailbox);

    app.setup();

    simLog.info("Simulator", "Initialised. [b]=short press [l]=long press [q]=quit");

    // Main loop — input and app.loop() on main thread
    while (running) {
        simInput.handleInput();
        app.loop();

        // Touch console/input windows so ncurses redraws them
        // (the matrix refreshes every frame and can cause other windows to blank)
        if (simInput.consoleWindow()) {
            touchwin(simInput.consoleWindow());
            wrefresh(simInput.consoleWindow());
        }
        if (simInput.inputWindow()) {
            touchwin(simInput.inputWindow());
            wrefresh(simInput.inputWindow());
        }

        usleep(10000);  // 10ms tick
    }

    // Cleanup
    simInput.cleanupScreen();
    simDisplay.cleanupScreen();
    endwin();

    return 0;
}
