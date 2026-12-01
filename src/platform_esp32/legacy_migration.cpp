// ABOUTME: Reads legacy ESP32 Preferences namespaces and writes to new flat storage
// ABOUTME: Runs once at boot; skips if migration_done flag is set
#include "src/platform_esp32/legacy_migration.h"
#include "src/platform_esp32/esp32_storage.h"
#include <Preferences.h>

namespace bindicator {

static const char* legacyStateToString(int state) {
    switch (state) {
        case 0: return "IDLE";        // NO_COLLECTION
        case 1: return "BIN_DUE";     // RECYCLING_DUE
        case 2: return "BIN_DUE";     // RUBBISH_DUE
        case 3: return "COMPLETED";
        case 4: return "LOADING";
        case 5: return "SETUP";
        case 6: return "ERROR_API";
        case 7: return "ERROR_WIFI";
        default: return "";
    }
}

static void migrateString(Preferences& legacy, const char* legacyKey,
                           Esp32Storage& storage, const char* newKey) {
    if (!storage.getString(newKey).empty()) return;
    String val = legacy.getString(legacyKey, "");
    if (val.length() > 0) {
        storage.putString(newKey, std::string(val.c_str()));
    }
}

void migrateLegacyPreferences(Esp32Storage& storage) {
    if (storage.getString("migration_done") == "1") return;

    Preferences legacy;

    // Migrate from "system" namespace
    if (legacy.begin("system", true)) {  // read-only
        migrateString(legacy, "wifi_ssid", storage, "wifi_ssid");
        migrateString(legacy, "wifi_pass", storage, "wifi_password");
        migrateString(legacy, "calendar_id", storage, "calendar_id");

        if (storage.getString("device_state").empty()) {
            int state = legacy.getInt("state", -1);
            if (state >= 0) {
                const char* stateStr = legacyStateToString(state);
                if (stateStr[0] != '\0') {
                    storage.putString("device_state", stateStr);
                }
            }
        }

        if (storage.getString("completed_at").empty()) {
            int completedTime = legacy.getInt("completed_time", 0);
            if (completedTime > 0) {
                storage.putString("completed_at", std::to_string(completedTime));
            }
        }

        legacy.end();
    }

    // Migrate from "oauth" namespace (NVS key <= 15 chars: "oauth_refresh")
    if (legacy.begin("oauth", true)) {  // read-only
        migrateString(legacy, "refresh_token", storage, "oauth_refresh");
        legacy.end();
    }

    storage.putString("migration_done", "1");
}

}  // namespace bindicator
