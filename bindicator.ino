// ABOUTME: ESP32 entry point — creates platform objects and delegates to App
// ABOUTME: Thin wiring layer; all logic lives in app/ and services/
#include "platform_esp32/esp32_display.h"
#include "platform_esp32/esp32_network.h"
#include "platform_esp32/esp32_http_server.h"
#include "platform_esp32/esp32_storage.h"
#include "platform_esp32/esp32_input.h"
#include "platform_esp32/esp32_clock.h"
#include "platform_esp32/esp32_task_runner.h"
#include "platform_esp32/esp32_log.h"
#include "platform_esp32/legacy_migration.h"
#include "platform/mailbox.h"
#include "app/app.h"
#include "app/calendar_result.h"
#include "app/state_change.h"

// Hardware configuration
#define LED_PIN 48
#define LED_COUNT 64
#define BUTTON_PIN 0
#define BRIGHTNESS 50

Esp32Display espDisplay(LED_PIN, LED_COUNT, BRIGHTNESS);
Esp32Network espNetwork;
Esp32HttpServer espHttpServer;
Esp32Storage espStorage;
Esp32Input espInput(BUTTON_PIN);
Esp32Clock espClock;
Esp32TaskRunner espTaskRunner;
Esp32Log espLog;
Mailbox<CalendarResult> calendarMailbox(4);
Mailbox<StateChange> renderMailbox(8);

App app(espDisplay, espNetwork, espHttpServer, espStorage, espInput, espClock,
        espTaskRunner, espLog, calendarMailbox, renderMailbox);

void setup() {
    Serial.begin(115200);
    migrateLegacyPreferences(espStorage);
    app.setup();
}

void loop() {
    app.loop();
}
