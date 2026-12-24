// ABOUTME: ESP32 entry point — creates platform objects and delegates to App
// ABOUTME: Thin wiring layer; all logic lives in src/app/ and src/services/
#include "src/platform_esp32/esp32_display.h"
#include "src/platform_esp32/esp32_network.h"
#include "src/platform_esp32/esp32_http_server.h"
#include "src/platform_esp32/esp32_storage.h"
#include "src/platform_esp32/esp32_input.h"
#include "src/platform_esp32/esp32_clock.h"
#include "src/platform_esp32/esp32_task_runner.h"
#include "src/platform_esp32/esp32_log.h"
#include "src/platform_esp32/esp32_firmware_updater.h"
#include "src/platform_esp32/legacy_migration.h"
#include "src/platform/mailbox.h"
#include "src/app/app.h"
#include "src/app/calendar_result.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif

// Hardware configuration (Waveshare ESP32-S3-Matrix)
#define LED_PIN 14
#define LED_COUNT 64
#define BUTTON_PIN 2
// Keep brightness low to prevent overheating (per Waveshare ESP32-S3-Matrix docs)
#define BRIGHTNESS 20

static bindicator::OAuthCredentials loadCredentials() {
    bindicator::OAuthCredentials creds;
#if __has_include("secrets.h")
    creds.clientId = OAUTH_CLIENT_ID;
    creds.clientSecret = OAUTH_CLIENT_SECRET;
    creds.redirectUri = OAUTH_REDIRECT_URI;
#endif
    return creds;
}

bindicator::Esp32Display espDisplay(LED_PIN, LED_COUNT, BRIGHTNESS);
bindicator::Esp32Network espNetwork;
bindicator::Esp32HttpServer espHttpServer;
bindicator::Esp32Storage espStorage;
bindicator::Esp32Input espInput(BUTTON_PIN);
bindicator::Esp32Clock espClock;
bindicator::Esp32TaskRunner espTaskRunner;
bindicator::Esp32Log espLog;
bindicator::Esp32FirmwareUpdater espFirmwareUpdater(espLog);
bindicator::Mailbox<bindicator::CalendarResult> calendarMailbox(4);

bindicator::App app(espDisplay, espNetwork, espHttpServer, espStorage, espInput,
                    espClock, espTaskRunner, espLog, calendarMailbox,
                    espFirmwareUpdater, loadCredentials());

void setup() {
    Serial.begin(115200);
    espDisplay.begin();
    espStorage.begin();
    bindicator::migrateLegacyPreferences(espStorage);
    app.setup();
}

void loop() {
    app.loop();
}
