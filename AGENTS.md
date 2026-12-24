# AGENTS.md

This file provides guidance to agents such as Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

The Bindicator is an ESP32-based IoT device that displays which bins (rubbish/recycling/etc.) need to be put out based on Google Calendar events. It features an LED matrix display, button interface, OAuth authentication with Google Calendar, and a web interface for setup and status.

The firmware uses a layered architecture with platform abstractions inside `namespace bindicator`, enabling the same application logic to run on ESP32 hardware and a native desktop simulator. All dependencies are injected — there are no globals in `src/`.

## Tickets

Bindicator's tickets live in Macro, not Linear. Use the `macro` MCP server to find, file and update them. They are tasks in the [Bindicator initiative](https://macro.com/app/initiative/01a23291-660f-7240-a5dd-f6fe7414b1f5); file new tasks there.

## Hardware Platform

- **Target**: ESP32 (specifically ESP32-S3)
- **Board FQBN**: `esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=no_fs` (2 MB × 2 dual OTA slots, NVS preserved at `0x9000`)
- **Default Port**: `/dev/cu.usbmodem2101`
- **Build System**: Arduino CLI via Makefile
- **Libraries**: `Adafruit NeoPixel`, `ArduinoJson` (v7)

## Development Commands

### Building and Uploading (Arduino)

```bash
make                # Build and upload firmware to device
make compile        # Build only (no upload)
make nocache        # Clean build and upload
make just-upload    # Upload existing build without recompiling
make ota            # Build and upload firmware over Wi-Fi to http://bindicator.local/api/ota (override with OTA_HOST=...)
make ota-upload     # Upload existing OTA build over Wi-Fi without recompiling
make monitor        # Open serial monitor (auto-reconnects)
make update         # Update Arduino platform packages
make simulator      # Build native desktop simulator (ncurses UI + localhost HTTP server)
make sim-run        # Build + run simulator (web UI at http://127.0.0.1:8080)
make sim-clean      # Clean simulator build artifacts
make test           # Build and run all native C++ unit tests
make enclosure      # Copy the enclosure design from the open nurb app; rebuild print files and pictures
make hooks          # Turn on the git hooks (once per clone; needs gitleaks)
```

The hooks in `.githooks/` scan staged changes on commit, and unpushed commits on push, for secrets.

### Testing (Native C++)

```bash
cd tests
./run_tests.sh      # Build and run all unit tests (requires GoogleTest + ArduinoJson)
make test           # Alternative: run tests directly
```

Tests require GoogleTest discoverable via pkg-config (`brew install googletest`) and ArduinoJson (`~/Documents/Arduino/libraries/ArduinoJson/src`, overridable with `ARDUINO_JSON_INC`).

### Enclosure

The 3D-printed case is designed in the nurb app (project "Bindicator"), through the `nurb` MCP server or by hand. `enclosure/design/` is a copy that `make enclosure` overwrites, so make design changes in nurb, never in that folder. See `enclosure/README.md`.

### Cloud Function

The `cloud-run/` directory contains a Google Cloud Function (Node.js) used as the OAuth redirect handler for the device setup process. It validates `device_ip` (private LAN IP, `localhost`, or `*.local`) and `callback_path` (`/oauth_callback`) before issuing a 302 redirect.

### Desktop Simulator (Native)

- Lives in `simulator/` and runs the real application code with simulator platform implementations in an ncurses UI
- Serves the real web UI on `http://127.0.0.1:8080` (override with `SIMULATOR_PORT=...`)
- Set `SIMULATOR_EPHEMERAL=1` for in-memory-only storage
- Build/run via `make simulator` or `make sim-run` (requires g++, pthreads, ncurses, curl)
- Keyboard controls: `b` = short press, `l` = long press, `q` = quit

## Architecture Overview

### Layer Model

Four layers under `src/` (required so Arduino CLI auto-compiles all `.cpp` files recursively). All code lives in `namespace bindicator` to avoid collisions with ESP32 Arduino core globals (`Network`, `WebServer`).

```
┌──────────────────────────────────────────────────┐
│  Application     State machine, renderer,        │
│  (src/app/)      task orchestration               │
├──────────────────────────────────────────────────┤
│  Services        Config, auth, calendar,         │
│  (src/services/) web server                       │
├──────────────────────────────────────────────────┤
│  Platform        Display, Network, HttpServer,   │
│  Abstractions    Storage, Input, Clock,           │
│  (src/platform/) TaskRunner, Log, Mailbox         │
├──────────────────────────────────────────────────┤
│  Platform Impl   ESP32  │  Simulator  │  Fakes   │
│                  (build picks one)               │
└──────────────────────────────────────────────────┘
```

### Platform Abstractions (`src/platform/`)

Pure abstract classes defining hardware contracts. No implementation, no state.

- **Display** — pixel buffer for an 8x8 LED grid (`setPixel`, `clear`, `show`, `setBrightness`)
- **Network** — WiFi connectivity (`connect`, `startAP`, `stopAP`, `startMDNS`, `getLocalIp`) and HTTP client (`get`, `post`)
- **HttpServer** — route registration, streaming uploads (`onUpload`), and request handling for the built-in web server
- **FirmwareUpdater** — streaming OTA flash writes (`begin`, `write`, `end`, `abort`), build version reporting, reboot, and deferred bootloader rollback confirmation (`markCurrentFirmwareValid`)
- **Storage** — flat key-value persistence (`getString`, `putString`, `remove`, `clear`)
- **Input** — button events with debouncing (`poll` returns `NONE`, `SHORT_PRESS`, or `LONG_PRESS`)
- **Clock** — wall time (`now`, `localNow`, `utcOffsetSeconds`), monotonic time (`millis`), NTP sync, timezone
- **TaskRunner** — concurrency primitive (`createTask`, `delay`)
- **Log** — structured logging with levels (DEBUG, INFO, WARN, ERROR) and tags

**Mailbox** (`src/platform/mailbox.h`) is a typed, thread-safe, single-producer/single-consumer channel. It is a concrete template class selected at build time via `#ifdef`: `src/platform_esp32/esp32_mailbox.h` (FreeRTOS mutex + semaphore + `std::deque`, safe for C++ types), `simulator/platform_simulator/sim_mailbox.h` (`std::mutex` + `std::condition_variable` + `std::deque`), or `tests/fakes/fake_mailbox.h` (synchronous for tests). All three drop the oldest item when full.

### Platform Implementations

**ESP32** (`src/platform_esp32/`): wraps Arduino/ESP-IDF APIs. `Esp32Storage` wraps `Preferences` with lazy NVS open (never in a global constructor) and mutex synchronization; `Esp32Display` wraps `Adafruit_NeoPixel` with 180-degree mounting rotation; `Esp32Clock` translates common IANA timezones to POSIX TZ strings and uses `configTzTime`; `Esp32Network` wraps WiFi + HTTPClient with timeouts and transient retries; `Esp32Input` implements 50ms software debouncing.

**Simulator** (`simulator/platform_simulator/`): wraps ncurses, pthreads, libcurl, and a non-blocking localhost POSIX socket HTTP server (`SimHttpServer`). Runs the same application code on the desktop.

### Services (`src/services/`)

Business logic. Each service receives platform abstractions via constructor injection and uses `ArduinoJson` (v7) for all JSON parsing and serialisation.

- **ConfigService** — typed access to persistent configuration (WiFi credentials, calendar ID, reset hour, timezone, bin types). Bin types are stored as serialised JSON and are user-configurable.
- **AuthService** — Google OAuth2 lifecycle: token refresh with 60s expiry safety buffer, 401 invalidation, auth code exchange, mutex-protected storage. Dependencies: Network, Storage, Clock, Log.
- **CalendarService** — queries Google Calendar for today's events (using local RFC 3339 timezone offset and URL-encoded calendar ID), matches event summaries in `items` against configured bin type patterns, deduplicates due bins, and retries once on HTTP 401. Dependencies: Network, AuthService, ConfigService, Clock, Log.
- **WebServer** — registers HTTP routes and serves a self-contained setup & status web UI (including custom bin type editor with colour pickers, Google Calendar picker, timezone/reset hour, Wi-Fi, and quick actions). Notifies `App` of live config changes via callbacks.

Shared helpers: `src/services/bin_type_json.h` and `src/services/url_utils.h`.

### Application Layer (`src/app/`)

- **Bindicator** — core state machine. Pure logic — no display, no network, no tasks. States: `LOADING`, `SETUP`, `IDLE`, `BIN_DUE`, `COMPLETED`, `ERROR_WIFI`, `ERROR_API`. Implements `StateProvider` for read-only state access. Tracks completion day/hour (`completed_at`, `completed_day`, `completed_hr`) so `shouldReset()` only resets once a reset boundary passes after completion.
- **Renderer** — drives the LED display from the main loop at ~30 FPS. Uses time-based animations (`clock_.millis()`) and overflow-safe 0–255 colour scaling.
- **App** — top-level container. Restores persisted state on boot, wires all services and web callbacks, schedules 15-minute periodic calendar polling, handles `RetryPolicy` exponential backoff for `ERROR_API` and `ERROR_WIFI`, and drives `Renderer` from `loop()`.

Shared types in `src/app/`: `BinType`, `Colour`, `BindicatorState`, `StateChange`, `CalendarResult`, `RetryPolicy`, `StateProvider`.

### Threading Model

- **Main loop** (`App::loop()`) — owns `Bindicator` and `Renderer`. Polls `Input`, processes web server callbacks and `HttpServer::handleClient()`, reads `CalendarResult` from `calendarMailbox_`, checks reset boundaries, manages WiFi/AP/mDNS and retry schedules, and renders at ~30 FPS.
- **Calendar task** (Core 0 / pthread) — spawned on demand (boot, 15-minute poll, retry, reset, or manual check) to call `CalendarService::checkToday()` and post `CalendarResult` to `calendarMailbox_`. Guarded by `calendarCheckInFlight_` so only one check runs at a time.

### Network Reachability

The web server is always running. AP mode activates in `SETUP` state or when WiFi is lost (`ERROR_WIFI`). In normal operation, the device is reachable via `bindicator.local` or its home network IP. `/oauth` derives the callback host from the HTTP `Host` header (falling back to `Network::getLocalIp()`).

### Persistent State

All state persists via the `Storage` interface (flat key-value). Every key is **≤ 15 characters** to satisfy ESP32 NVS limits:

- **Configuration**: `wifi_ssid`, `wifi_password`, `calendar_id`, `reset_hour`, `timezone`, `bin_types`
- **OAuth**: `oauth_refresh`, `oauth_access`, `oauth_expiry`
- **Device state**: `device_state`, `due_bin_types`, `completed_at`, `completed_day`, `completed_hr`, `migration_done`

On boot, `App::setup()` restores state from storage. Legacy Preferences namespaces (`system`, `oauth`) from pre-rewrite firmware are migrated once on first boot (`src/platform_esp32/legacy_migration.cpp`).

## Testing Strategy

The platform abstraction layer makes every component testable with fakes (`tests/fakes/`). Tests use GoogleTest (discovered via pkg-config) and compile production code with `-DTESTING`.

### Test Suite (`tests/unit/`)

Covers:
- State machine transitions, persistence, same-day & next-day reset boundaries (`bindicator_new_test.cpp`)
- Calendar event parsing (pretty-printed Google JSON, top-level summary immunity, dedup, cancelled events, nested `calendarList`, 401 retry, URL encoding & UTC offset) (`calendar_service_test.cpp`)
- OAuth token refresh, pretty-printed JSON, safety buffer, 401 invalidation, URL encoding, NVS key lengths (`auth_service_test.cpp`)
- Configuration defaults, NVS key lengths, corrupt-input safety, bin type serialisation (`config_service_test.cpp`)
- Renderer animation selection, overflow-safe 0–255 pulsing, time-based spinner, frame pacing (`renderer_test.cpp`)
- Web server route responses, validation, callbacks, OAuth host resolution, custom bins UI (`web_server_test.cpp`)
- Mailbox FIFO & drop-oldest semantics (`mailbox_test.cpp`)
- App container wiring, reboot recovery, periodic polling, backoff retries, button input, live web callbacks (`app_test.cpp`)
- Shared type compilation (`types_compile_test.cpp`)

## Code Structure Notes

- All source files start with two `ABOUTME:` comment lines explaining what the file does
- All headers in `src/` use both `#pragma once` and `#ifndef BINDICATOR_...` include guards (Arduino CLI stages sketch headers across paths)
- All firmware code lives under `src/` and inside `namespace bindicator`
- Keep all Storage/NVS keys ≤ 15 characters
- State changes must go through `Bindicator::transitionTo()` / `markBinsDone()` / `undoBinsDone()` to ensure persistence
- No globals in `src/` — everything via dependency injection through constructors
- `secrets.h` (uncommitted) supplies `OAUTH_CLIENT_ID`, `OAUTH_CLIENT_SECRET`, `OAUTH_REDIRECT_URI` to `bindicator.ino` and `simulator/main.cpp`
