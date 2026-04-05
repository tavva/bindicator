# Bindicator Rewrite: Architecture Design

## Goal

Rewrite the Bindicator firmware with a clean, layered architecture that is
testable, extensible, and free from the coupling and consistency problems in the
current codebase.

## Key Design Decisions

These decisions emerged from discussion and shape every layer of the design.

1. **Full rewrite, not incremental migration.** The current wiring (global
   externs, implicit init order, scattered HTTP) is pervasive enough that
   rewiring in place offers no advantage over starting clean.

2. **Platform abstraction layer.** Display, network, HTTP server, storage,
   input, clock, and task management are pure interfaces. ESP32 and the desktop
   simulator are both platform targets — the simulator is not a mock of Arduino.

3. **Configurable bin types.** Bin types (name, calendar pattern, display
   colour) are user data, not hardcoded enums. The system supports any number of
   bin types. Ships with sensible defaults (recycling, rubbish).

4. **Web server always running.** Setup and normal modes coexist. The device
   serves a status page and allows reconfiguration without entering a dedicated
   setup mode. See "Network Reachability" section for how users reach the device
   in each state.

5. **Configurable reset hour.** The completed state resets at a configurable
   hour (default 3am), triggering a fresh calendar check.

6. **Local time throughout.** All time comparisons (reset hour, "today" for
   calendar queries) use local time. Timezone is user-configurable.

7. **Dependency injection throughout.** No globals. A top-level `App` container
   creates all components and passes dependencies via constructors.

---

## Layer Model

Four layers. Each depends only on layers below it.

```
┌──────────────────────────────────────────────────┐
│  Application     State machine, task             │
│                  orchestration, rendering         │
├──────────────────────────────────────────────────┤
│  Services        Calendar, auth, config,         │
│                  web server                       │
├──────────────────────────────────────────────────┤
│  Platform        Display, Network, HttpServer,   │
│  Abstractions    Storage, Input, Clock, TaskRunner│
├──────────────────────────────────────────────────┤
│  Platform Impl   ESP32  │  Simulator             │
│                  (build picks one)               │
└──────────────────────────────────────────────────┘
```

---

## Platform Abstractions

Pure abstract classes. No implementation, no state — just contracts.

### Display

Owns a pixel buffer. Provides raw control over a grid of coloured pixels.

```cpp
class Display {
public:
    virtual void setPixel(uint8_t x, uint8_t y, Colour colour) = 0;
    virtual void clear() = 0;
    virtual void show() = 0;  // flush buffer to hardware
    virtual void setBrightness(uint8_t level) = 0;
    virtual uint8_t width() const = 0;
    virtual uint8_t height() const = 0;
    virtual ~Display() = default;
};
```

Animation logic does not belong here. The `Renderer` in the Application layer
drives animations by calling these methods.

### Network

Connectivity and HTTP in one interface.

```cpp
struct HttpResponse {
    int statusCode;
    String body;
};

class Network {
public:
    // WiFi
    virtual bool connect(const String& ssid, const String& password) = 0;
    virtual bool isConnected() = 0;
    virtual void startAP(const String& name) = 0;
    virtual void stopAP() = 0;
    virtual void startMDNS(const String& hostname) = 0;
    virtual void stopMDNS() = 0;

    // HTTP
    virtual HttpResponse get(const String& url, const Headers& headers) = 0;
    virtual HttpResponse post(const String& url, const String& body,
                              const Headers& headers) = 0;
    virtual ~Network() = default;
};
```

Transient HTTP failures (5xx, timeouts) are retried automatically inside the
platform implementation with exponential backoff. Application code does not
handle retries.

### Storage

Flat key-value persistence.

```cpp
class Storage {
public:
    virtual String getString(const String& key,
                             const String& defaultValue = "") = 0;
    virtual void putString(const String& key, const String& value) = 0;
    virtual void remove(const String& key) = 0;
    virtual void clear() = 0;
    virtual ~Storage() = default;
};
```

ESP32 implementation wraps Preferences. Simulator implementation reads and
writes a JSON file.

### Input

Reports button events. Debouncing and long-press detection live inside the
platform implementation.

```cpp
enum class InputEvent { NONE, SHORT_PRESS, LONG_PRESS };

class Input {
public:
    virtual InputEvent poll() = 0;
    virtual ~Input() = default;
};
```

### Clock

Wall time and monotonic time. Keeps time concerns out of business logic.

```cpp
struct LocalTime {
    int hour;    // 0-23
    int minute;  // 0-59
    int year, month, day;
};

class Clock {
public:
    virtual time_t now() = 0;            // absolute UTC epoch seconds
    virtual LocalTime localNow() = 0;    // broken-down local time
    virtual uint32_t millis() = 0;       // monotonic, for intervals
    virtual void syncTime() = 0;         // trigger NTP sync
    virtual void setTimezone(const String& tz) = 0;  // e.g. "Europe/London"
    virtual ~Clock() = default;
};
```

`now()` returns absolute UTC epoch seconds (used for persistence: `completed_at`,
token expiry). `localNow()` returns broken-down local time (used for reset hour
comparison and "today" calendar queries). The timezone is configured via
`ConfigService` and applied at startup. The ESP32 implementation uses POSIX
timezone support (`setenv("TZ", ...)`). The simulator uses the host's timezone
by default.

Tests inject a fake clock to make time-dependent logic deterministic.

### HttpServer

Serves HTTP requests. Provides route registration and request handling.

```cpp
struct HttpRequest {
    String method;
    String path;
    String body;
    Headers headers;
    std::map<String, String> params;
};

using RouteHandler = std::function<HttpResponse(const HttpRequest&)>;

class HttpServer {
public:
    virtual void on(const String& path, const String& method,
                    RouteHandler handler) = 0;
    virtual void handleClient() = 0;  // process pending requests
    virtual void begin(uint16_t port = 80) = 0;
    virtual ~HttpServer() = default;
};
```

ESP32 implementation wraps `WebServer` from the Arduino library. Simulator
implementation uses a lightweight HTTP library or socket-based server.

Separated from `Network` because client HTTP (making requests) and server HTTP
(handling requests) are distinct concerns with different platform dependencies.

### TaskRunner

Wraps the concurrency primitive (FreeRTOS or pthreads).

```cpp
class TaskRunner {
public:
    virtual void createTask(std::function<void()> fn,
                            const char* name,
                            int core, int priority) = 0;
    virtual void delay(uint32_t ms) = 0;
    virtual ~TaskRunner() = default;
};
```

**Mailboxes** are typed, thread-safe, single-producer/single-consumer channels.
`Mailbox<T>` has a single API defined in `platform/mailbox.h`:

```cpp
template<typename T>
class Mailbox {
public:
    Mailbox(size_t capacity);
    void send(const T& item);
    bool receive(T& item, uint32_t timeoutMs);
};
```

The implementation is platform-selected at build time: `platform_esp32/esp32_mailbox.h`
wraps FreeRTOS queues, `simulator/platform_simulator/sim_mailbox.h` uses mutex + condition
variable. The build system includes the correct platform header. Because
`Mailbox` is a concrete class (not virtual), it avoids the C++ limitation that
virtual functions cannot be templates.

The entry point (`.ino` or `main.cpp`) creates the mailboxes and passes them
into `App`, just like the other platform objects. `App` does not construct
mailboxes itself. Two are used:

1. **Calendar results mailbox** — the calendar task posts results; `App::loop()`
   reads them and updates the state machine.
2. **Renderer state queue** — `App::loop()` posts state changes; the Renderer
   task reads them and updates the display.

Each mailbox has exactly one writer and one reader.

---

## Services

Business logic. Each service takes platform abstractions via its constructor.
Services never touch hardware directly.

### AuthService

```
Dependencies: Network, Storage
```

Manages the full OAuth2 lifecycle.

- `getAccessToken()` — returns a valid token. Refreshes automatically if
  expired. Returns empty string if no refresh token exists (signals that auth is
  needed).
- `startAuthFlow()` — returns the URL the user should visit to authorise the
  device.
- `handleCallback(code)` — exchanges the auth code for tokens and stores the
  refresh token.
- `isAuthorised()` — true if a refresh token exists in storage.

Token storage uses `Storage` with keys like `oauth_refresh_token`,
`oauth_access_token`, `oauth_token_expiry`.

### CalendarService

```
Dependencies: Network, AuthService, ConfigService
```

Checks what bins are due and provides calendar browsing for setup.

- `checkToday()` — returns `std::vector<BinType>` of all matching bin types for
  today. Gets a valid token from AuthService, queries the Google Calendar API
  for today's events, matches event titles against configured bin type patterns.
  Returns an empty vector if no bins are due.
- `listCalendars()` — returns a list of the user's calendars (id, name). Used
  during setup so the user can choose which calendar contains bin events.

Returns an error if the API call fails (auth failure, network error).

### ConfigService

```
Dependencies: Storage
```

Typed access to all configuration. Each setting has a getter, a setter, and a
default.

| Setting | Key | Default |
|---|---|---|
| WiFi SSID | `wifi_ssid` | `""` |
| WiFi password | `wifi_password` | `""` |
| Calendar ID | `calendar_id` | `"primary"` |
| Reset hour | `reset_hour` | `3` |
| Timezone | `timezone` | `"Europe/London"` |
| Bin types | `bin_types` | see below |

**Bin types** are stored as serialised JSON:

```json
[
  {"name": "recycling", "pattern": "(recycling)", "r": 0, "g": 255, "b": 0},
  {"name": "rubbish", "pattern": "(rubbish)", "r": 255, "g": 0, "b": 0}
]
```

`getBinTypes()` returns `std::vector<BinType>`. `setBinTypes(...)` serialises
and stores.

`isConfigured()` returns true if WiFi credentials, OAuth token, and calendar ID
are all present.

### WebServer

```
Dependencies: HttpServer, ConfigService, AuthService, CalendarService,
              StateProvider
```

Always running. Serves two sets of routes:

**Setup routes** — WiFi configuration, OAuth flow initiation and callback,
calendar selection. Available regardless of device state.

**Status routes** — current state (which bins are due, last check time, error
info). Lightweight JSON endpoint plus a simple HTML status page.

`StateProvider` is a read-only interface that the `Bindicator` state machine
implements:

```cpp
class StateProvider {
public:
    virtual BindicatorState getState() const = 0;
    virtual std::vector<BinType> getDueBins() const = 0;
    virtual ~StateProvider() = default;
};
```

The `WebServer` reads from `StateProvider` on each request. Since the web server
runs in `App::loop()` on the main thread (the same thread that owns the state
machine), no synchronisation is needed.

The web server starts once at boot and never stops. No create/destroy lifecycle.

---

## Application Layer

### BinType

Data class representing a type of bin.

```cpp
struct BinType {
    String name;      // "recycling", "rubbish", "garden waste"
    String pattern;   // "(recycling)" — matched against event titles
    Colour colour;    // display colour on the LED matrix
};
```

### Bindicator (State Machine)

```
Dependencies: Clock, ConfigService
```

The core state machine. Pure logic — no display, no network, no tasks, no
queues.

**States:**

| State | Meaning |
|---|---|
| `LOADING` | Startup. Waiting for WiFi and time sync. |
| `SETUP` | Needs configuration (missing WiFi, OAuth, or calendar). |
| `IDLE` | Connected, no bins due. |
| `BIN_DUE` | One or more bins need to go out. Carries `vector<BinType>`. |
| `COMPLETED` | Bins marked as done. Resets at the configured hour. |
| `ERROR_WIFI` | WiFi connection lost. Retrying with backoff. |
| `ERROR_API` | Calendar API error. Retrying with backoff. |

**Threading Model: Single Owner**

Only one thread — the main loop (`App::loop()`) — may read or mutate the
`Bindicator` state machine. No other thread touches it directly.

The calendar task runs on a background thread (Core 0). When it finishes a
check, it posts results to a thread-safe mailbox (see `TaskRunner` below).
`App::loop()` reads the mailbox and calls `transitionTo()` based on the result.

This eliminates the need for mutexes on the state machine. The only shared data
structure is the mailbox, which is inherently thread-safe (FreeRTOS queue /
pthread mutex+condvar).

**Transitions:**

All state changes go through `transitionTo(newState)`. This method:

1. Validates the transition (rejects illegal ones).
2. Records the old state.
3. Updates the current state.
4. Persists the state to `Storage`.

After calling `transitionTo()`, `App::loop()` pushes a `StateChange` to the
Renderer's queue (see "State Change Notification" below).

**Key behaviours:**

- `COMPLETED` transitions to `LOADING` (not `IDLE`) when `Clock::localNow()`
  passes the configured reset hour. The `App` loop detects this and triggers an
  immediate calendar re-check, which sets the correct state (`IDLE` or
  `BIN_DUE`) based on today's events. This avoids a window where the display
  shows "no bins due" before the next scheduled poll.
- Error states use exponential backoff: initial 30s, max 5min, 2x multiplier.
- `markBinsDone()` transitions from `BIN_DUE` to `COMPLETED`.
- `undoBinsDone()` transitions from `COMPLETED` back to `BIN_DUE`.

### State Change Notification

The `App` loop polls `Bindicator::getState()` each tick. When it detects a
change, it notifies all interested components:

```cpp
struct StateChange {
    BindicatorState oldState;
    BindicatorState newState;
    std::vector<BinType> binTypes;  // populated when entering BIN_DUE
};
```

The `Renderer` receives state changes via a thread-safe queue (one queue per
consumer). The `WebServer` reads current state directly from the state machine
on each request — it does not need a queue since it runs in the main loop.

This avoids the single-queue-multiple-consumer problem. Each consumer gets
state changes through the mechanism that suits its threading model.

### Renderer

```
Dependencies: Display, Clock
```

Receives state changes from the `App` loop via a thread-safe queue and drives
the display. Owns all animation
logic:

- `LOADING` — spinning animation
- `IDLE` — display off or dim heartbeat
- `BIN_DUE` — pulses in the colour(s) of the due bin type(s). Multiple bins
  cycle between colours.
- `COMPLETED` — brief confirmation, then dim
- `ERROR_*` — error indicator pattern
- `SETUP` — setup mode indicator

The Renderer runs on its own task (Core 1, high priority) to keep animations
smooth regardless of what the calendar or network tasks are doing.

### App (Container)

The top-level wiring. The only place that knows about concrete types.

```cpp
class App {
public:
    App(Display& display, Network& network, HttpServer& httpServer,
        Storage& storage, Input& input, Clock& clock,
        TaskRunner& taskRunner, Log& log,
        Mailbox<CalendarResult>& calendarMailbox,
        Mailbox<StateChange>& renderMailbox);
    void setup();
    void loop();
};
```

`App::setup()`:

1. Creates ConfigService and AuthService (depend only on platform abstractions).
2. Creates CalendarService (depends on AuthService).
3. Creates the state machine (Bindicator — depends on Clock, ConfigService).
4. Creates WebServer (depends on HttpServer, ConfigService, AuthService,
   CalendarService, and Bindicator as StateProvider).
5. Creates the Renderer (depends on Display, Clock).
4. Starts tasks:
   - **Render task** (Core 1) — Renderer listens for events, drives display.
   - **Calendar task** (Core 0) — periodically calls `CalendarService::checkToday()`
     and feeds results to the state machine.
   - **Main loop** — handles Input polling, time-based transitions (completed
     reset), and WebServer request handling.

`App::loop()`:

1. Poll Input for button events. Short press → `markBinsDone()`. Long press →
   trigger setup or other action.
2. Check if completed state should reset (clock vs configured hour).
3. Let WebServer handle pending HTTP requests.

### Entry Points

**ESP32 (`bindicator.ino`):**

```cpp
// Create ESP32 platform implementations
Esp32Display display;
Esp32Network network;
Esp32HttpServer httpServer;
Esp32Storage storage;
Esp32Input input(BUTTON_PIN);
Esp32Clock clock;
Esp32TaskRunner taskRunner;
Esp32Log log;
Mailbox<CalendarResult> calendarMailbox(4);
Mailbox<StateChange> renderMailbox(8);

App app(display, network, httpServer, storage, input, clock, taskRunner, log,
        calendarMailbox, renderMailbox);

void setup() { app.setup(); }
void loop()  { app.loop(); }
```

**Simulator (`main.cpp`):**

```cpp
SimDisplay display;
SimNetwork network;
SimHttpServer httpServer;
SimStorage storage("simulator-state.json");
SimInput input;       // reads from ncurses keyboard
SimClock clock;
SimTaskRunner taskRunner;  // pthreads
SimLog log;
Mailbox<CalendarResult> calendarMailbox(4);
Mailbox<StateChange> renderMailbox(8);

App app(display, network, httpServer, storage, input, clock, taskRunner, log,
        calendarMailbox, renderMailbox);

int main() {
    app.setup();
    while (running) { app.loop(); }
}
```

Both entry points are thin — just platform construction and delegation.

---

## Cross-Cutting Concerns

### Logging

```cpp
enum class LogLevel { DEBUG, INFO, WARN, ERROR };

class Log {
public:
    virtual void log(LogLevel level, const char* tag,
                     const char* message) = 0;
    virtual ~Log() = default;
};
```

ESP32 writes to Serial. Simulator writes to a log panel or stderr. Log level
defaults to INFO and can be changed at compile time via a build flag.

Every service and the state machine receives a `Log` reference via its
constructor. Replaces all scattered `Serial.println` calls.

### Error Recovery

One `RetryPolicy` struct used everywhere:

```cpp
struct RetryPolicy {
    uint32_t initialDelayMs = 30000;  // 30 seconds
    uint32_t maxDelayMs = 300000;     // 5 minutes
    float multiplier = 2.0;
};
```

Both WiFi reconnection and API error recovery use the same policy. No more
inconsistent retry strategies across different components.

### HTTP Retry

Transient failures (HTTP 5xx, connection timeouts) are retried inside the
`Network` implementation with the same exponential backoff. Auth failures (401)
are not retried — they signal `AuthService` to refresh the token.

Application code calls `network.get(url, headers)` and receives either a
successful response or a persistent failure. It never manages retry loops.

---

## Network Reachability

How users reach the device depends on its state.

| State | WiFi Mode | How user reaches device |
|---|---|---|
| `SETUP` (no WiFi creds) | AP only ("Bindicator Setup") | Connect to AP, browse to `192.168.4.1` |
| `SETUP` (has WiFi, missing OAuth/calendar) | STA + AP | Via `bindicator.local` or home network IP; AP (`192.168.4.1`) as fallback |
| `LOADING` / `IDLE` / `BIN_DUE` / `COMPLETED` | STA only | Via `bindicator.local` or home network IP |
| `ERROR_WIFI` | STA (reconnecting) + AP | AP (`192.168.4.1`) as fallback while WiFi is down |

**Rules:**

- AP mode activates whenever the device is in `SETUP` state or when WiFi
  connection is lost (`ERROR_WIFI`). In `SETUP`, AP remains active even if STA
  is also connected — this ensures the user can always reach the device during
  configuration.
- AP mode deactivates when the device leaves `SETUP` and STA is connected and
  stable. In normal operation, AP is off.
- In `ERROR_WIFI`, AP activates as a fallback. It deactivates once STA
  reconnects.
- mDNS (`bindicator.local`) is registered only when STA is connected. It is not
  available in AP-only mode — users must use `192.168.4.1` in that case.
- The web server binds to all interfaces and serves the same routes regardless
  of whether the client arrived via AP or STA.

---

## Persistence Schema

All persistent state uses the `Storage` interface (flat key-value). Keys are
chosen to preserve compatibility with existing deployed devices where possible.

### Configuration Keys

| Key | Type | Default | Notes |
|---|---|---|---|
| `wifi_ssid` | string | `""` | |
| `wifi_password` | string | `""` | |
| `calendar_id` | string | `"primary"` | Matches current default to avoid breaking existing devices |
| `reset_hour` | string (int) | `"3"` | Hour in local time (0-23) |
| `timezone` | string | `"Europe/London"` | POSIX timezone identifier |
| `bin_types` | string (JSON) | `[{"name":"recycling","pattern":"(recycling)","r":0,"g":255,"b":0},{"name":"rubbish","pattern":"(rubbish)","r":255,"g":0,"b":0}]` | |
| `oauth_refresh_token` | string | `""` | Migrated from `oauth:refresh_token` |
| `oauth_access_token` | string | `""` | In-memory in current firmware; now persisted |
| `oauth_token_expiry` | string (long) | `"0"` | Epoch seconds |

### State Keys

| Key | Type | Notes |
|---|---|---|
| `device_state` | string | Persisted state name for reboot recovery |
| `due_bin_types` | string (JSON) | Which bins are due (for reboot recovery in `BIN_DUE` state) |
| `completed_at` | string (long) | Epoch seconds when bins were marked done |

### Reboot Recovery

On boot, the device reads `device_state` from storage:

- If `BIN_DUE`: restore from `due_bin_types` and transition to `BIN_DUE`.
- If `COMPLETED`: check `completed_at` against current time and reset hour. If
  the reset hour has passed, transition to `LOADING` and trigger a calendar
  check. Otherwise restore `COMPLETED`.
- Any other value (or empty): start in `LOADING` and follow the normal startup
  flow.

State is written to storage on every transition via `transitionTo()`.

### Migration from Current Firmware

The current firmware uses two Preferences namespaces:

**Namespace `system`:**
`wifi_ssid`, `wifi_pass`, `calendar_id`, `state` (int), `completed_time` (int),
`bin_taken` (int), `bin_type` (int), `force_setup`.

**Namespace `oauth`:**
`refresh_token`.

On first boot after flashing, an ESP32-specific migration function reads legacy
Preferences namespaces and writes values to the new flat Storage format. Key mapping:

| Legacy (namespace:key) | New key |
|---|---|
| `system:wifi_ssid` | `wifi_ssid` |
| `system:wifi_pass` | `wifi_password` |
| `system:calendar_id` | `calendar_id` |
| `system:state` | `device_state` |
| `system:completed_time` | `completed_at` |
| `oauth:refresh_token` | `oauth_refresh_token` |

This one-time migration runs once and does not add ongoing complexity. The
legacy `bin_type`, `bin_taken`, and `force_setup` keys are not migrated as the
new bin type system is data-driven.

---

## Testing Strategy

The platform abstraction layer makes every service testable with fakes.

### Fake Implementations

Each platform abstraction gets a test fake:

- `FakeDisplay` — records calls, exposes pixel buffer for assertions.
- `FakeNetwork` — returns preconfigured HTTP responses. Records requests.
- `FakeHttpServer` — records registered routes, allows simulating requests.
- `FakeStorage` — in-memory key-value store.
- `FakeInput` — returns a sequence of programmed events.
- `FakeClock` — manually advanced. Deterministic.
- `FakeTaskRunner` — runs tasks synchronously for predictable test execution.

### Test Coverage Targets

| Component | Coverage |
|---|---|
| Bindicator (state machine) | All transitions, edge cases, reset timing |
| CalendarService | Parsing, pattern matching, multiple bins, errors |
| AuthService | Token refresh, expiry, missing credentials |
| ConfigService | Defaults, serialisation, bin type CRUD |
| Renderer | Correct animation selection per state |
| WebServer | Route responses, setup flow |
| RetryPolicy | Backoff calculation, max delay cap |

### Integration Tests

End-to-end tests wire up real services with fake platform implementations. For
example: "device boots with valid config → connects to WiFi → checks calendar →
finds recycling due → displays green pulse." These exercise the full dependency
chain without hardware.

---

## File Structure

```
bindicator/
├── platform/
│   ├── display.h
│   ├── network.h
│   ├── http_server.h
│   ├── storage.h
│   ├── input.h
│   ├── clock.h
│   ├── task_runner.h
│   ├── mailbox.h          # API only; impl selected by build
│   └── log.h
├── platform_esp32/
│   ├── esp32_display.cpp/h
│   ├── esp32_network.cpp/h
│   ├── esp32_http_server.cpp/h
│   ├── esp32_storage.cpp/h
│   ├── esp32_input.cpp/h
│   ├── esp32_clock.cpp/h
│   ├── esp32_task_runner.cpp/h
│   └── esp32_mailbox.h        # FreeRTOS queue impl
├── simulator/platform_simulator/
│   ├── sim_display.cpp/h
│   ├── sim_network.cpp/h
│   ├── sim_http_server.cpp/h
│   ├── sim_storage.cpp/h
│   ├── sim_input.cpp/h
│   ├── sim_clock.cpp/h
│   ├── sim_task_runner.cpp/h
│   └── sim_mailbox.h          # mutex+condvar impl
├── services/
│   ├── auth_service.cpp/h
│   ├── calendar_service.cpp/h
│   ├── config_service.cpp/h
│   └── web_server.cpp/h
├── app/
│   ├── bindicator.cpp/h        # state machine
│   ├── renderer.cpp/h          # display/animation logic
│   ├── app.cpp/h               # container and wiring
│   ├── bin_type.h              # BinType struct
│   ├── event.h                 # Event struct and types
│   ├── state.h                 # BindicatorState enum
│   └── retry_policy.h          # RetryPolicy struct
├── tests/
│   ├── fakes/
│   │   ├── fake_display.h
│   │   ├── fake_network.h
│   │   ├── fake_http_server.h
│   │   ├── fake_storage.h
│   │   ├── fake_input.h
│   │   ├── fake_clock.h
│   │   └── fake_task_runner.h
│   ├── test_bindicator.cpp
│   ├── test_calendar_service.cpp
│   ├── test_auth_service.cpp
│   ├── test_config_service.cpp
│   ├── test_renderer.cpp
│   └── test_web_server.cpp
├── bindicator.ino              # ESP32 entry point
├── Makefile
└── docs/
    └── plans/
```

---

## Migration Notes

This is a rewrite, not a migration. However:

- **Persistent storage keys** should match the current ones where possible, so
  existing devices retain their WiFi credentials and OAuth tokens after
  flashing new firmware.
- **The cloud function** (`cloud-run/`) is unchanged — it handles the OAuth
  redirect and is independent of the firmware architecture.
- **Serial commands** can be reimplemented as a debug service that reads from
  Serial and calls into the state machine and services. Lower priority — the
  web status page covers most of the same ground.
