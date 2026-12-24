// ABOUTME: Entry point for Bindicator desktop simulator
// ABOUTME: Creates simulator platform objects (including localhost web server) and runs App
#include <signal.h>
#include <unistd.h>
#include <ncurses.h>
#include <cstdlib>

#include "platform_simulator/sim_display.h"
#include "platform_simulator/sim_network.h"
#include "platform_simulator/sim_http_server.h"
#include "platform_simulator/sim_storage.h"
#include "platform_simulator/sim_input.h"
#include "platform_simulator/sim_clock.h"
#include "platform_simulator/sim_task_runner.h"
#include "platform_simulator/sim_log.h"
#include "platform_simulator/sim_firmware_updater.h"
#include "src/platform/mailbox.h"
#include "src/app/app.h"
#include "src/app/calendar_result.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif

static volatile bool running = true;

static void signalHandler(int) {
    running = false;
}

static bindicator::OAuthCredentials loadCredentials() {
    bindicator::OAuthCredentials creds;
#if __has_include("secrets.h")
    creds.clientId = OAUTH_CLIENT_ID;
    creds.clientSecret = OAUTH_CLIENT_SECRET;
    creds.redirectUri = OAUTH_REDIRECT_URI;
#endif
    return creds;
}

int main() {
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    uint16_t httpPort = 8080;
    if (const char* envPort = getenv("SIMULATOR_PORT")) {
        int parsed = std::atoi(envPort);
        if (parsed > 0 && parsed < 65536) {
            httpPort = static_cast<uint16_t>(parsed);
        }
    }

    initscr();
    start_color();
    use_default_colors();
    cbreak();
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);

    bindicator::SimInput simInput;
    bindicator::SimLog simLog(&simInput);
    bindicator::SimDisplay simDisplay;
    bindicator::SimNetwork simNetwork(simLog, "127.0.0.1:" + std::to_string(httpPort));
    bindicator::SimHttpServer simHttpServer(simLog, httpPort);
    bindicator::SimStorage simStorage;
    bindicator::SimClock simClock;
    bindicator::SimTaskRunner simTaskRunner;
    bindicator::SimFirmwareUpdater simFirmwareUpdater(simLog);
    bindicator::Mailbox<bindicator::CalendarResult> calendarMailbox(4);

    simDisplay.initScreen();
    simInput.initScreen();

    simLog.info("Simulator", "Bindicator Simulator starting...");

    bindicator::App app(simDisplay, simNetwork, simHttpServer, simStorage,
                        simInput, simClock, simTaskRunner, simLog,
                        calendarMailbox, simFirmwareUpdater, loadCredentials());

    app.setup();

    simLog.info("Simulator",
                ("Web UI: http://127.0.0.1:" + std::to_string(simHttpServer.listenPort()) +
                 "  [b]=short [l]=long [q]=quit").c_str());

    while (running && !simInput.quitRequested()) {
        simInput.handleInput();
        app.loop();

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

    simInput.cleanupScreen();
    simDisplay.cleanupScreen();
    endwin();

    return 0;
}
