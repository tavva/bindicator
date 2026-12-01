// ABOUTME: One-time migration of legacy Preferences keys to new flat Storage
// ABOUTME: Reads from old namespaces (system, oauth) and writes to Esp32Storage
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_LEGACY_MIGRATION_H
#define BINDICATOR_SRC_PLATFORM_ESP32_LEGACY_MIGRATION_H

namespace bindicator {

class Esp32Storage;

void migrateLegacyPreferences(Esp32Storage& storage);

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_LEGACY_MIGRATION_H
