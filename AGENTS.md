# AGENTS.md

This file provides guidance to agents such as Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

The Bindicator is an ESP32-based IoT device that displays which bins (rubbish/recycling/etc.) need to be put out based on Google Calendar events. It features an LED matrix display, button interface, OAuth authentication with Google Calendar, and a web interface for setup and status.

The firmware uses a layered architecture with platform abstractions, enabling the same application logic to run on ESP32 hardware and a native desktop simulator. All dependencies are injected — there are no globals.

## Tickets

Bindicator's tickets live in Macro, not Linear. Use the `macro` MCP server to find, file and update them. They are tasks in the [Bindicator initiative](https://macro.com/app/initiative/01a23291-660f-7240-a5dd-f6fe7414b1f5); file new tasks there.

## Hardware Platform

- **Target**: ESP32 (specifically ESP32-S3)
- **Board FQBN**: `esp32:esp32:esp32s3:CDCOnBoot=cdc`
- **Default Port**: `/dev/cu.usbmodem2101`
- **Build System**: Arduino CLI via Makefile

## Development Commands

### Building and Uploading (Arduino)

```bash
make                # Build and upload firmware to device
make compile        # Build only (no upload)
make nocache        # Clean build and upload
make just-upload    # Upload existing build without recompiling
make monitor        # Open serial monitor (auto-reconnects)
make update         # Update Arduino platform packages
make simulator      # Build native desktop simulator (ncurses UI)
make sim-run        # Build + run simulator
make sim-clean      # Clean simulator build artifacts
```

### Testing (Native C++)

```bash
cd tests
./run_tests.sh      # Build and run all unit tests (requires GoogleTest)
make test           # Alternative: run tests directly
```

Tests require GoogleTest discoverable via pkg-config. Install with: `brew install googletest`

### Cloud Function

The `cloud-run/` directory contains a Google Cloud Function (Node.js) used as the OAuth redirect handler for the device setup process.

### Desktop Simulator (Native)

- Lives in `simulator/` and runs the real application code with simulator platform implementations in an ncurses UI
- Build/run via `make simulator` or `make sim-run` (requires g++, pthreads, ncurses, curl)
- Keyboard controls: `b` = short press, `l` = long press, `q` = quit

## Architecture Overview

### Layer Model

Four layers. Each depends only on layers below it.

```
┌──────────────────────────────────────────────────┐
│  Application     State machine, renderer,        │
│                  task orchestration               │
├──────────────────────────────────────────────────┤
│  Services        Config, auth, calendar,         │
│                  web server                       │
├──────────────────────────────────────────────────┤
│  Platform        Display, Network, HttpServer,   │
│  Abstractions    Storage, Input, Clock,           │
│                  TaskRunner, Log                  │
├──────────────────────────────────────────────────┤
│  Platform Impl   ESP32  │  Simulator  │  Fakes   │
│                  (build picks one)               │
└──────────────────────────────────────────────────┘
```

### Platform Abstractions (`platform/`)

Pure abstract classes defining hardware contracts. No implementation, no state.

- **Display** — pixel buffer for an 8x8 LED grid (`setPixel`, `clear`, `show`, `setBrightness`)
- **Network** — WiFi connectivity (`connect`, `startAP`, `stopAP`, `startMDNS`) and HTTP client (`get`, `post`)
- **HttpServer** — route registration and request handling for the built-in web server
- **Storage** — flat key-value persistence (`getString`, `putString`, `remove`, `clear`)
- **Input** — button events with debouncing (`poll` returns `NONE`, `SHORT_PRESS`, or `LONG_PRESS`)
- **Clock** — wall time (`now`, `localNow`), monotonic time (`millis`), NTP sync, timezone
- **TaskRunner** — concurrency primitive (`createTask`, `delay`)
- **Log** — structured logging with levels (DEBUG, INFO, WARN, ERROR) and tags

**Mailbox** (`platform/mailbox.h`) is a typed, thread-safe, single-producer/single-consumer channel. It is a concrete template class (not virtual) whose implementation is selected at build time via `#ifdef`: `platform_esp32/esp32_mailbox.h` (FreeRTOS queues), `simulator/platform_simulator/sim_mailbox.h` (mutex + condition variable), or `tests/fakes/fake_mailbox.h` (synchronous for tests).

### Platform Implementations

**ESP32** (`platform_esp32/`): wraps Arduino/ESP-IDF APIs. `Esp32Storage` wraps Preferences, `Esp32Network` wraps WiFi + HTTPClient, `Esp32Display` wraps NeoPixel, etc.

**Simulator** (`simulator/platform_simulator/`): wraps ncurses, pthreads, and host OS APIs. Runs the same application code on the desktop.

### Services (`services/`)

Business logic. Each service receives platform abstractions via constructor injection.

- **ConfigService** — typed access to persistent configuration (WiFi credentials, calendar ID, reset hour, timezone, bin types). Bin types are stored as serialised JSON and are user-configurable — not hardcoded enums.
- **AuthService** — Google OAuth2 lifecycle: token refresh, auth code exchange, token caching. Dependencies: Network, Storage, Clock.
- **CalendarService** — queries Google Calendar for today's events, matches titles against configured bin type patterns, returns matching `BinType` entries. Dependencies: Network, AuthService, ConfigService, Clock.
- **WebServer** — registers HTTP routes on the platform HttpServer. Always running — setup and status routes coexist. Reads current state via the `StateProvider` interface. Dependencies: HttpServer, ConfigService, AuthService, CalendarService, StateProvider.

A shared `bin_type_json.h` and `json_utils.h` provide JSON serialisation helpers used across services.

### Application Layer (`app/`)

- **Bindicator** — the core state machine. Pure logic — no display, no network, no tasks. States: `LOADING`, `SETUP`, `IDLE`, `BIN_DUE`, `COMPLETED`, `ERROR_WIFI`, `ERROR_API`. Implements `StateProvider` for read-only state access. Dependencies: Clock, ConfigService, Storage.
- **Renderer** — drives the LED display based on state changes. Owns all animation logic (loading spinner, bin image pulse, completion flash, error patterns). Dependencies: Display, Clock.
- **App** — the top-level container. Creates all services, wires dependencies, manages task lifecycle. The only place that knows about concrete types. Dependencies: all platform abstractions + both mailboxes.

Shared types in `app/`: `BinType`, `Colour`, `BindicatorState`, `StateChange`, `CalendarResult`, `RetryPolicy`, `StateProvider`.

### Threading Model

The firmware uses two FreeRTOS tasks (pthreads in the simulator):

- **Main loop** (`App::loop()`) — owns the state machine. Polls Input, checks for completed-state reset, reads calendar results from the mailbox, handles web server requests, detects state changes and pushes them to the render mailbox.
- **Calendar task** (Core 0) — periodically calls `CalendarService::checkToday()` and posts `CalendarResult` to the calendar mailbox.
- **Render task** (Core 1) — reads `StateChange` from the render mailbox and calls `Renderer::render()` to drive animations.

Only the main loop reads or mutates the `Bindicator` state machine. Cross-thread communication uses `Mailbox<T>` — each mailbox has exactly one writer and one reader. No mutexes are needed on the state machine.

### Dependency Injection

No globals anywhere. The entry point (`bindicator.ino` for ESP32, `simulator/main.cpp` for simulator) creates all platform objects and passes them into `App`. `App::setup()` creates services in dependency order and passes them to each other via constructors.

### Network Reachability

The web server is always running. AP mode activates when the device is in `SETUP` state or when WiFi is lost (`ERROR_WIFI`). In normal operation, the device is reachable via `bindicator.local` or its home network IP. mDNS is only available when STA is connected.

### Calendar Event Detection

The system scans Google Calendar for today's events and matches titles against configured bin type patterns. Default patterns: `(recycling)` and `(rubbish)`. Bin types (name, pattern, colour) are data stored in ConfigService, not hardcoded.

### Persistent State

All state persists via the `Storage` interface (flat key-value). Key categories:

- **Configuration**: `wifi_ssid`, `wifi_password`, `calendar_id`, `reset_hour`, `timezone`, `bin_types`
- **OAuth**: `oauth_refresh_token`, `oauth_access_token`, `oauth_token_expiry`
- **Device state**: `device_state`, `due_bin_types`, `completed_at`

On boot, the device restores state from storage. `COMPLETED` checks the reset hour (default 3am local time) to decide whether to reset. Legacy Preferences namespaces from the old firmware are migrated on first boot (`platform_esp32/legacy_migration.cpp`).

## Testing Strategy

The platform abstraction layer makes every component testable with fakes. Tests use GoogleTest (discovered via pkg-config).

### Test Fakes (`tests/fakes/`)

Each platform abstraction has an in-memory fake: `FakeDisplay`, `FakeNetwork`, `FakeHttpServer`, `FakeStorage`, `FakeInput`, `FakeClock`, `FakeTaskRunner`, `FakeLog`, `FakeMailbox`. These are injected into real service and application code — tests exercise real logic, not mocked behaviour.

### Test Suite (`tests/unit/`)

88 unit and integration tests covering:
- State machine transitions, edge cases, and reset timing (`bindicator_new_test.cpp`)
- Calendar event parsing and bin type matching (`calendar_service_test.cpp`)
- OAuth token refresh, expiry, and auth flow (`auth_service_test.cpp`)
- Configuration defaults and bin type serialisation (`config_service_test.cpp`)
- Renderer animation selection per state (`renderer_test.cpp`)
- Web server route responses (`web_server_test.cpp`)
- Mailbox thread safety (`mailbox_test.cpp`)
- App container wiring, WiFi/AP management, state change detection (`app_test.cpp`)
- Shared type compilation (`types_compile_test.cpp`)

Tests compile production C++ code with `-DTESTING` flag and link against the fake implementations.

## Important Files

- `bindicator.ino` — ESP32 entry point (creates platform objects, delegates to App)
- `app/app.cpp/h` — top-level container, wiring, task management
- `app/bindicator.cpp/h` — core state machine
- `app/renderer.cpp/h` — display/animation logic
- `app/state.h` — `BindicatorState` enum and string conversion
- `app/bin_type.h` — `BinType` struct
- `app/state_provider.h` — read-only state interface
- `platform/` — abstract interfaces for all hardware dependencies
- `platform/mailbox.h` — build-time dispatch to platform-specific Mailbox implementation
- `platform_esp32/` — ESP32 implementations of platform interfaces
- `platform_esp32/legacy_migration.cpp/h` — one-time migration from old Preferences format
- `simulator/platform_simulator/` — simulator implementations of platform interfaces
- `simulator/main.cpp` — simulator entry point
- `services/config_service.cpp/h` — persistent configuration access
- `services/auth_service.cpp/h` — OAuth2 token management
- `services/calendar_service.cpp/h` — Google Calendar API integration
- `services/web_server.cpp/h` — HTTP route registration for setup and status
- `services/bin_type_json.h` — JSON serialisation for bin types
- `services/json_utils.h` — shared JSON parsing helpers
- `tests/fakes/` — test fakes for platform abstractions
- `tests/unit/` — unit and integration tests
- `secrets.h` — OAuth credentials (not committed)
- `cloud-run/` — Google Cloud Function for OAuth redirect

## Code Structure Notes

- All source files start with two `ABOUTME:` comment lines explaining what the file does
- Header files use `#pragma once`
- State changes must go through `Bindicator::transitionTo()` to ensure persistence
- No globals — everything via dependency injection through constructors
- The state machine is single-owner: only the main loop mutates it
- OAuth tokens are automatically refreshed when expired (handled in `AuthService`)
- ESP32 builds use `-DESP32_PLATFORM`; tests use `-DTESTING`
