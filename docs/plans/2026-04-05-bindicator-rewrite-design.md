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

2. **Platform abstraction layer.** Display, network, storage, input, clock, and
   task management are pure interfaces. ESP32 and the desktop simulator are both
   platform targets — the simulator is not a mock of Arduino.

3. **Configurable bin types.** Bin types (name, calendar pattern, display
   colour) are user data, not hardcoded enums. The system supports any number of
   bin types. Ships with sensible defaults (recycling, rubbish).

4. **Web server always running.** Setup and normal modes coexist. The device
   serves a status page and allows reconfiguration without entering a dedicated
   setup mode.

5. **Configurable reset hour.** The completed-to-idle transition defaults to
   3am but is user-configurable.

6. **Dependency injection throughout.** No globals. A top-level `App` container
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
│  Platform        Display, Network, Storage,      │
│  Abstractions    Input, Clock, TaskRunner         │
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
class Clock {
public:
    virtual time_t now() = 0;         // wall clock (UTC)
    virtual uint32_t millis() = 0;    // monotonic, for intervals
    virtual void syncTime() = 0;      // trigger NTP sync
    virtual ~Clock() = default;
};
```

Tests inject a fake clock to make time-dependent logic deterministic.

### TaskRunner

Wraps the concurrency primitive (FreeRTOS or pthreads).

```cpp
class TaskRunner {
public:
    virtual void createTask(std::function<void()> fn,
                            const char* name,
                            int core, int priority) = 0;
    virtual QueueHandle createQueue(size_t size) = 0;
    virtual void send(QueueHandle queue, const Event& item) = 0;
    virtual bool receive(QueueHandle queue, Event& item,
                         uint32_t timeoutMs) = 0;
    virtual void delay(uint32_t ms) = 0;
    virtual ~TaskRunner() = default;
};
```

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

One job: check what bins are due today.

- `checkToday()` — returns `std::vector<BinType>` of all matching bin types for
  today. Gets a valid token from AuthService, queries the Google Calendar API
  for today's events, matches event titles against configured bin type patterns.

Returns an empty vector if no bins are due. Throws or returns an error if the
API call fails (auth failure, network error).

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
| Calendar ID | `calendar_id` | `""` |
| Reset hour | `reset_hour` | `3` |
| Bin types | `bin_types` | see below |

**Bin types** are stored as serialised JSON:

```json
[
  {"name": "recycling", "pattern": "(recycling)", "colour": "#00FF00"},
  {"name": "rubbish", "pattern": "(rubbish)", "colour": "#FF0000"}
]
```

`getBinTypes()` returns `std::vector<BinType>`. `setBinTypes(...)` serialises
and stores.

`isConfigured()` returns true if WiFi credentials, OAuth token, and calendar ID
are all present.

### WebServer

```
Dependencies: Network, ConfigService, AuthService, CalendarService
```

Always running. Serves two sets of routes:

**Setup routes** — WiFi configuration, OAuth flow initiation and callback,
calendar selection. Available regardless of device state.

**Status routes** — current state (which bins are due, last check time, error
info). Lightweight JSON endpoint plus a simple HTML status page.

The web server starts once at boot and never stops. Route handlers read current
state from the other services. No create/destroy lifecycle.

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

The core state machine. Pure logic — no display, no network, no tasks.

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

**Transitions:**

All state changes go through `transitionTo(newState)`. This method:

1. Validates the transition (rejects illegal ones).
2. Records the old state.
3. Updates the current state.
4. Pushes a state-change event to the event queue.

The state machine does not act on transitions — it only records state and emits
events. Other components (Renderer, tasks) react to those events.

**Key behaviours:**

- `COMPLETED` transitions to `IDLE` when `Clock::now()` passes the configured
  reset hour.
- Error states use exponential backoff: initial 30s, max 5min, 2x multiplier.
- `markBinsDone()` transitions from `BIN_DUE` to `COMPLETED`.
- `undoBinsDone()` transitions from `COMPLETED` back to `BIN_DUE`.

### Events

State changes propagate through an event queue.

```cpp
struct Event {
    EventType type;       // STATE_CHANGED, CHECK_REQUESTED, etc.
    BindicatorState oldState;
    BindicatorState newState;
    std::vector<BinType> binTypes;  // populated when entering BIN_DUE
    uint32_t timestamp;
};
```

The `Renderer` and `WebServer` consume events. The `TaskRunner` provides the
queue.

### Renderer

```
Dependencies: Display, Clock, TaskRunner (runs on its own task)
```

Subscribes to state-change events and drives the display. Owns all animation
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
    App(Display& display, Network& network, Storage& storage,
        Input& input, Clock& clock, TaskRunner& taskRunner);
    void setup();
    void loop();
};
```

`App::setup()`:

1. Creates services (ConfigService, AuthService, CalendarService, WebServer).
2. Creates the state machine (Bindicator).
3. Creates the Renderer.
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
Esp32Storage storage;
Esp32Input input(BUTTON_PIN);
Esp32Clock clock;
Esp32TaskRunner taskRunner;

App app(display, network, storage, input, clock, taskRunner);

void setup() { app.setup(); }
void loop()  { app.loop(); }
```

**Simulator (`main.cpp`):**

```cpp
SimDisplay display;
SimNetwork network;
SimStorage storage("simulator-state.json");
SimInput input;       // reads from ncurses keyboard
SimClock clock;
SimTaskRunner taskRunner;  // pthreads

App app(display, network, storage, input, clock, taskRunner);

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

ESP32 writes to Serial. Simulator writes to a log panel or stderr. Log level is
configurable at runtime (stored in ConfigService).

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

## Testing Strategy

The platform abstraction layer makes every service testable with fakes.

### Fake Implementations

Each platform abstraction gets a test fake:

- `FakeDisplay` — records calls, exposes pixel buffer for assertions.
- `FakeNetwork` — returns preconfigured HTTP responses. Records requests.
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
│   ├── storage.h
│   ├── input.h
│   ├── clock.h
│   ├── task_runner.h
│   └── log.h
├── platform_esp32/
│   ├── esp32_display.cpp/h
│   ├── esp32_network.cpp/h
│   ├── esp32_storage.cpp/h
│   ├── esp32_input.cpp/h
│   ├── esp32_clock.cpp/h
│   └── esp32_task_runner.cpp/h
├── platform_simulator/
│   ├── sim_display.cpp/h
│   ├── sim_network.cpp/h
│   ├── sim_storage.cpp/h
│   ├── sim_input.cpp/h
│   ├── sim_clock.cpp/h
│   └── sim_task_runner.cpp/h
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
