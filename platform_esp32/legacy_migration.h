// ABOUTME: One-time migration of legacy Preferences keys to new flat Storage
// ABOUTME: Reads from old namespaces (system, oauth) and writes to Esp32Storage
#pragma once

class Esp32Storage;

void migrateLegacyPreferences(Esp32Storage& storage);
