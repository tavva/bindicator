# Bindicator Rewrite Implementation Plan

> **For Claude:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Rewrite the Bindicator firmware with the layered architecture defined in `docs/plans/2026-04-05-bindicator-rewrite-design.md`.

**Architecture:** Four layers (platform abstractions → platform implementations → services → application) with dependency injection, no globals, and TDD throughout. See the design doc for full details.

**Tech Stack:** C++17, GoogleTest (1.17.0 via pkg-config), Arduino CLI for ESP32-S3, ncurses + curl for simulator.

**Build command (tests):** `cd tests && make test` — all tests must pass after every task.

**Branch:** Work on a `rewrite` branch. The old code stays on `main` until the rewrite is complete.

---

### Task 1: Create branch and scaffold directory structure

**Files:**
- Create: `platform/` directory
- Create: `services/` directory
- Create: `app/` directory
- Create: `tests/fakes/` directory
- Modify: `tests/Makefile`

**Step 1: Create the rewrite branch**

```bash
git checkout -b rewrite
```

**Step 2: Create new directories**

```bash
mkdir -p platform platform_esp32 services app tests/fakes simulator/platform_simulator
```

**Step 3: Create a minimal test Makefile for the new code**

Create `tests/Makefile` — replace the existing one. The old tests reference old code that will eventually be removed; we start fresh. Keep the old test files for now (they still compile against old code) but add a new target for the rewrite tests.

```makefile
CXX = g++
CXXFLAGS = -std=c++17 -Wall -I.. -I. -DTESTING $(shell pkg-config --cflags gtest)
GTEST_FLAGS = $(shell pkg-config --libs gtest gtest_main) -pthread

# New rewrite tests — add source files here as they are created
REWRITE_TEST_SRCS =
REWRITE_IMPL_SRCS =

REWRITE_OBJS = $(REWRITE_TEST_SRCS:.cpp=.o) $(REWRITE_IMPL_SRCS:.cpp=.o)
REWRITE_BIN = unit/rewrite_test_runner

# Legacy tests (old code, kept until rewrite is complete)
LEGACY_TEST_SRCS = unit/utils_test.cpp \
            unit/bindicator_test.cpp \
            unit/time_manager_test.cpp \
            unit/config_manager_test.cpp \
            mocks/freertos_mock.cpp \
            mocks/Arduino.cpp \
            mocks/time_mock.cpp \
            ../utils.cpp \
            ../bindicator.cpp \
            ../time_manager.cpp \
            ../config_manager.cpp

LEGACY_OBJS = $(LEGACY_TEST_SRCS:.cpp=.o)
LEGACY_BIN = unit/test_runner

.PHONY: all clean test test-legacy test-rewrite

all: test

test: test-rewrite test-legacy

test-rewrite: $(REWRITE_BIN)
	./$(REWRITE_BIN)

test-legacy: $(LEGACY_BIN)
	./$(LEGACY_BIN)

$(REWRITE_BIN): $(REWRITE_OBJS)
	$(CXX) $(REWRITE_OBJS) -o $@ $(GTEST_FLAGS)

$(LEGACY_BIN): $(LEGACY_OBJS)
	$(CXX) $(LEGACY_OBJS) -o $@ $(GTEST_FLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(REWRITE_OBJS) $(LEGACY_OBJS) $(REWRITE_BIN) $(LEGACY_BIN)
```

**Step 4: Verify legacy tests still pass**

Run: `cd tests && make clean && make test-legacy`
Expected: All 25 existing tests pass.

**Step 5: Commit**

```bash
git add -A && git commit -m "Scaffold directory structure for rewrite"
```

---

### Task 2: Shared types and platform abstraction interfaces

**Files:**
- Create: `app/colour.h`
- Create: `app/bin_type.h`
- Create: `app/state.h`
- Create: `app/state_change.h`
- Create: `app/calendar_result.h`
- Create: `app/retry_policy.h`
- Create: `platform/display.h`
- Create: `platform/network.h`
- Create: `platform/http_server.h`
- Create: `platform/storage.h`
- Create: `platform/input.h`
- Create: `platform/clock.h`
- Create: `platform/task_runner.h`
- Create: `platform/log.h`

These are all pure headers with no implementation — structs, enums, and abstract
classes. No tests needed (nothing to test — no logic).

**Step 1: Create shared types**

`app/colour.h`:
```cpp
// ABOUTME: RGB colour representation for LED display
// ABOUTME: Used by BinType and Renderer for pixel colours
#pragma once

#include <cstdint>

struct Colour {
    uint8_t r;
    uint8_t g;
    uint8_t b;

    Colour(uint8_t red = 0, uint8_t green = 0, uint8_t blue = 0)
        : r(red), g(green), b(blue) {}

    bool operator==(const Colour& other) const {
        return r == other.r && g == other.g && b == other.b;
    }
};
```

`app/bin_type.h`:
```cpp
// ABOUTME: Data class for a type of bin (name, calendar pattern, display colour)
// ABOUTME: Configured by users, matched against calendar event titles
#pragma once

#include <string>
#include "colour.h"

struct BinType {
    std::string name;       // "recycling", "rubbish", "garden waste"
    std::string pattern;    // "(recycling)" — matched against event titles
    Colour colour;          // display colour on the LED matrix

    bool operator==(const BinType& other) const {
        return name == other.name && pattern == other.pattern && colour == other.colour;
    }
};
```

`app/state.h`:
```cpp
// ABOUTME: Bindicator state machine states
// ABOUTME: Defines all possible device states and string conversion
#pragma once

#include <cstring>

enum class BindicatorState {
    LOADING,
    SETUP,
    IDLE,
    BIN_DUE,
    COMPLETED,
    ERROR_WIFI,
    ERROR_API
};

inline const char* stateToString(BindicatorState state) {
    switch (state) {
        case BindicatorState::LOADING:    return "LOADING";
        case BindicatorState::SETUP:      return "SETUP";
        case BindicatorState::IDLE:       return "IDLE";
        case BindicatorState::BIN_DUE:    return "BIN_DUE";
        case BindicatorState::COMPLETED:  return "COMPLETED";
        case BindicatorState::ERROR_WIFI: return "ERROR_WIFI";
        case BindicatorState::ERROR_API:  return "ERROR_API";
    }
    return "UNKNOWN";
}

inline BindicatorState stringToState(const char* str) {
    if (strcmp(str, "LOADING") == 0)    return BindicatorState::LOADING;
    if (strcmp(str, "SETUP") == 0)      return BindicatorState::SETUP;
    if (strcmp(str, "IDLE") == 0)       return BindicatorState::IDLE;
    if (strcmp(str, "BIN_DUE") == 0)    return BindicatorState::BIN_DUE;
    if (strcmp(str, "COMPLETED") == 0)  return BindicatorState::COMPLETED;
    if (strcmp(str, "ERROR_WIFI") == 0) return BindicatorState::ERROR_WIFI;
    if (strcmp(str, "ERROR_API") == 0)  return BindicatorState::ERROR_API;
    return BindicatorState::LOADING;
}
```

`app/state_change.h`:
```cpp
// ABOUTME: Notification sent when the state machine transitions
// ABOUTME: Consumed by the Renderer via a mailbox
#pragma once

#include "state.h"
#include "bin_type.h"
#include <vector>

struct StateChange {
    BindicatorState oldState;
    BindicatorState newState;
    std::vector<BinType> binTypes;  // populated when entering BIN_DUE
};
```

`app/calendar_result.h`:
```cpp
// ABOUTME: Result posted by the calendar task to the main loop
// ABOUTME: Carries either a list of due bins or an error flag
#pragma once

#include "bin_type.h"
#include <vector>

struct CalendarResult {
    bool success;
    std::vector<BinType> dueBins;
};
```

`app/retry_policy.h`:
```cpp
// ABOUTME: Exponential backoff configuration for error recovery
// ABOUTME: Used by WiFi reconnection and API error retry
#pragma once

#include <cstdint>
#include <algorithm>

struct RetryPolicy {
    uint32_t initialDelayMs = 30000;   // 30 seconds
    uint32_t maxDelayMs = 300000;      // 5 minutes
    float multiplier = 2.0;

    uint32_t delayForAttempt(int attempt) const {
        float delay = initialDelayMs;
        for (int i = 0; i < attempt; i++) {
            delay *= multiplier;
        }
        return std::min(static_cast<uint32_t>(delay), maxDelayMs);
    }
};
```

**Step 2: Create platform abstraction interfaces**

`platform/display.h`:
```cpp
// ABOUTME: Abstract interface for pixel display hardware
// ABOUTME: ESP32 implementation drives LED matrix; simulator uses ncurses
#pragma once

#include <cstdint>
#include "../app/colour.h"

class Display {
public:
    virtual void setPixel(uint8_t x, uint8_t y, Colour colour) = 0;
    virtual void clear() = 0;
    virtual void show() = 0;
    virtual void setBrightness(uint8_t level) = 0;
    virtual uint8_t width() const = 0;
    virtual uint8_t height() const = 0;
    virtual ~Display() = default;
};
```

`platform/network.h`:
```cpp
// ABOUTME: Abstract interface for WiFi connectivity and HTTP client
// ABOUTME: Transient HTTP failures are retried inside the implementation
#pragma once

#include <string>
#include <map>

struct HttpResponse {
    int statusCode;
    std::string body;
};

using Headers = std::map<std::string, std::string>;

class Network {
public:
    virtual bool connect(const std::string& ssid, const std::string& password) = 0;
    virtual bool isConnected() = 0;
    virtual void startAP(const std::string& name) = 0;
    virtual void stopAP() = 0;
    virtual void startMDNS(const std::string& hostname) = 0;
    virtual void stopMDNS() = 0;

    virtual HttpResponse get(const std::string& url, const Headers& headers = {}) = 0;
    virtual HttpResponse post(const std::string& url, const std::string& body,
                              const Headers& headers = {}) = 0;

    virtual ~Network() = default;
};
```

`platform/http_server.h`:
```cpp
// ABOUTME: Abstract interface for serving HTTP requests
// ABOUTME: Separated from Network because client and server HTTP are distinct concerns
#pragma once

#include <string>
#include <map>
#include <functional>
#include "network.h"

struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
    Headers headers;
    std::map<std::string, std::string> params;
};

using RouteHandler = std::function<HttpResponse(const HttpRequest&)>;

class HttpServer {
public:
    virtual void on(const std::string& path, const std::string& method,
                    RouteHandler handler) = 0;
    virtual void handleClient() = 0;
    virtual void begin(uint16_t port = 80) = 0;
    virtual ~HttpServer() = default;
};
```

`platform/storage.h`:
```cpp
// ABOUTME: Abstract interface for key-value persistence
// ABOUTME: ESP32 wraps Preferences; simulator uses a JSON file
#pragma once

#include <string>

class Storage {
public:
    virtual std::string getString(const std::string& key,
                                  const std::string& defaultValue = "") = 0;
    virtual void putString(const std::string& key, const std::string& value) = 0;
    virtual void remove(const std::string& key) = 0;
    virtual void clear() = 0;
    virtual ~Storage() = default;
};
```

`platform/input.h`:
```cpp
// ABOUTME: Abstract interface for physical button input
// ABOUTME: Debouncing and long-press detection live in the platform implementation
#pragma once

enum class InputEvent { NONE, SHORT_PRESS, LONG_PRESS };

class Input {
public:
    virtual InputEvent poll() = 0;
    virtual ~Input() = default;
};
```

`platform/clock.h`:
```cpp
// ABOUTME: Abstract interface for wall clock, local time, and monotonic time
// ABOUTME: Tests inject a fake clock for deterministic time-dependent logic
#pragma once

#include <cstdint>
#include <ctime>
#include <string>

struct LocalTime {
    int hour;    // 0-23
    int minute;  // 0-59
    int year, month, day;
};

class Clock {
public:
    virtual time_t now() = 0;
    virtual LocalTime localNow() = 0;
    virtual uint32_t millis() = 0;
    virtual void syncTime() = 0;
    virtual void setTimezone(const std::string& tz) = 0;
    virtual ~Clock() = default;
};
```

`platform/task_runner.h`:
```cpp
// ABOUTME: Abstract interface for creating background tasks
// ABOUTME: Wraps FreeRTOS tasks on ESP32 or pthreads on simulator
#pragma once

#include <functional>
#include <cstdint>

class TaskRunner {
public:
    virtual void createTask(std::function<void()> fn,
                            const char* name,
                            int core, int priority) = 0;
    virtual void delay(uint32_t ms) = 0;
    virtual ~TaskRunner() = default;
};
```

`platform/log.h`:
```cpp
// ABOUTME: Abstract logging interface replacing scattered Serial.println calls
// ABOUTME: ESP32 writes to Serial; simulator writes to stderr or log panel
#pragma once

enum class LogLevel { DEBUG, INFO, WARN, ERROR };

class Log {
public:
    virtual void log(LogLevel level, const char* tag, const char* message) = 0;
    virtual ~Log() = default;

    void debug(const char* tag, const char* msg) { log(LogLevel::DEBUG, tag, msg); }
    void info(const char* tag, const char* msg)  { log(LogLevel::INFO, tag, msg); }
    void warn(const char* tag, const char* msg)  { log(LogLevel::WARN, tag, msg); }
    void error(const char* tag, const char* msg) { log(LogLevel::ERROR, tag, msg); }
};
```

**Step 3: Verify everything compiles**

Add a trivial test that includes all headers to verify they compile:

Create `tests/unit/types_compile_test.cpp`:
```cpp
// ABOUTME: Compilation test for shared types and platform interfaces
// ABOUTME: Ensures all headers compile cleanly with no missing includes
#include <gtest/gtest.h>

#include "app/colour.h"
#include "app/bin_type.h"
#include "app/state.h"
#include "app/state_change.h"
#include "app/calendar_result.h"
#include "app/retry_policy.h"
#include "platform/display.h"
#include "platform/network.h"
#include "platform/http_server.h"
#include "platform/storage.h"
#include "platform/input.h"
#include "platform/clock.h"
#include "platform/task_runner.h"
#include "platform/log.h"

TEST(TypesCompile, AllHeadersCompile) {
    SUCCEED();
}

TEST(RetryPolicy, DelayCalculation) {
    RetryPolicy policy{1000, 10000, 2.0};
    EXPECT_EQ(policy.delayForAttempt(0), 1000u);
    EXPECT_EQ(policy.delayForAttempt(1), 2000u);
    EXPECT_EQ(policy.delayForAttempt(2), 4000u);
    EXPECT_EQ(policy.delayForAttempt(3), 8000u);
    EXPECT_EQ(policy.delayForAttempt(4), 10000u);  // capped at max
}

TEST(StateConversion, RoundTrips) {
    EXPECT_EQ(stringToState(stateToString(BindicatorState::IDLE)), BindicatorState::IDLE);
    EXPECT_EQ(stringToState(stateToString(BindicatorState::BIN_DUE)), BindicatorState::BIN_DUE);
    EXPECT_EQ(stringToState(stateToString(BindicatorState::ERROR_WIFI)), BindicatorState::ERROR_WIFI);
}
```

Update `tests/Makefile` — add to REWRITE_TEST_SRCS:
```
REWRITE_TEST_SRCS = unit/types_compile_test.cpp
```

Run: `cd tests && make clean && make test`
Expected: All legacy tests pass + 3 new rewrite tests pass.

**Step 4: Commit**

```bash
git add -A && git commit -m "Add shared types and platform abstraction interfaces"
```

---

### Task 3: Test fakes

**Files:**
- Create: `tests/fakes/fake_storage.h`
- Create: `tests/fakes/fake_clock.h`
- Create: `tests/fakes/fake_display.h`
- Create: `tests/fakes/fake_input.h`
- Create: `tests/fakes/fake_network.h`
- Create: `tests/fakes/fake_http_server.h`
- Create: `tests/fakes/fake_task_runner.h`
- Create: `tests/fakes/fake_log.h`

All fakes are header-only implementations of the platform interfaces, used in
tests. Each is straightforward — store state in memory, expose it for assertions.

**Step 1: Create all fakes**

`tests/fakes/fake_storage.h`:
```cpp
// ABOUTME: In-memory key-value store for testing
// ABOUTME: Implements Storage interface with a std::map backing store
#pragma once

#include "platform/storage.h"
#include <map>

class FakeStorage : public Storage {
public:
    std::map<std::string, std::string> data;

    std::string getString(const std::string& key,
                          const std::string& defaultValue = "") override {
        auto it = data.find(key);
        return (it != data.end()) ? it->second : defaultValue;
    }

    void putString(const std::string& key, const std::string& value) override {
        data[key] = value;
    }

    void remove(const std::string& key) override {
        data.erase(key);
    }

    void clear() override {
        data.clear();
    }
};
```

`tests/fakes/fake_clock.h`:
```cpp
// ABOUTME: Manually controlled clock for deterministic time-dependent tests
// ABOUTME: Supports setting both UTC epoch and local time independently
#pragma once

#include "platform/clock.h"

class FakeClock : public Clock {
public:
    time_t utcTime = 0;
    LocalTime local = {0, 0, 2024, 1, 1};
    uint32_t monotonicMs = 0;
    std::string tz;

    time_t now() override { return utcTime; }
    LocalTime localNow() override { return local; }
    uint32_t millis() override { return monotonicMs; }
    void syncTime() override {}
    void setTimezone(const std::string& timezone) override { tz = timezone; }

    void advanceMs(uint32_t ms) { monotonicMs += ms; utcTime += ms / 1000; }
    void setLocalHour(int hour) { local.hour = hour; }
};
```

`tests/fakes/fake_display.h`:
```cpp
// ABOUTME: Records pixel operations for display assertions in tests
// ABOUTME: Exposes pixel buffer and call counts for verification
#pragma once

#include "platform/display.h"
#include <vector>

class FakeDisplay : public Display {
public:
    static const uint8_t W = 8;
    static const uint8_t H = 8;
    Colour pixels[H][W] = {};
    int showCount = 0;
    int clearCount = 0;
    uint8_t brightnessLevel = 128;

    void setPixel(uint8_t x, uint8_t y, Colour colour) override {
        if (x < W && y < H) pixels[y][x] = colour;
    }
    void clear() override {
        clearCount++;
        for (auto& row : pixels)
            for (auto& p : row) p = Colour();
    }
    void show() override { showCount++; }
    void setBrightness(uint8_t level) override { brightnessLevel = level; }
    uint8_t width() const override { return W; }
    uint8_t height() const override { return H; }
};
```

`tests/fakes/fake_input.h`:
```cpp
// ABOUTME: Programmable button input sequence for testing
// ABOUTME: Returns events from a pre-loaded queue, NONE when empty
#pragma once

#include "platform/input.h"
#include <queue>

class FakeInput : public Input {
public:
    std::queue<InputEvent> events;

    InputEvent poll() override {
        if (events.empty()) return InputEvent::NONE;
        auto e = events.front();
        events.pop();
        return e;
    }

    void push(InputEvent e) { events.push(e); }
};
```

`tests/fakes/fake_network.h`:
```cpp
// ABOUTME: Preconfigured HTTP responses and WiFi state for testing
// ABOUTME: Records all requests made for assertion
#pragma once

#include "platform/network.h"
#include <vector>
#include <queue>

struct RecordedRequest {
    std::string method;  // "GET" or "POST"
    std::string url;
    std::string body;
    Headers headers;
};

class FakeNetwork : public Network {
public:
    bool connected = false;
    bool apActive = false;
    std::string apName;
    std::string mdnsHostname;
    std::vector<RecordedRequest> requests;
    std::queue<HttpResponse> getResponses;
    std::queue<HttpResponse> postResponses;

    bool connect(const std::string& ssid, const std::string& password) override {
        connected = true;
        return true;
    }
    bool isConnected() override { return connected; }
    void startAP(const std::string& name) override { apActive = true; apName = name; }
    void stopAP() override { apActive = false; apName.clear(); }
    void startMDNS(const std::string& hostname) override { mdnsHostname = hostname; }
    void stopMDNS() override { mdnsHostname.clear(); }

    HttpResponse get(const std::string& url, const Headers& headers = {}) override {
        requests.push_back({"GET", url, "", headers});
        if (!getResponses.empty()) {
            auto r = getResponses.front();
            getResponses.pop();
            return r;
        }
        return {500, "No fake response configured"};
    }

    HttpResponse post(const std::string& url, const std::string& body,
                      const Headers& headers = {}) override {
        requests.push_back({"POST", url, body, headers});
        if (!postResponses.empty()) {
            auto r = postResponses.front();
            postResponses.pop();
            return r;
        }
        return {500, "No fake response configured"};
    }

    void enqueueGet(int status, const std::string& body) {
        getResponses.push({status, body});
    }
    void enqueuePost(int status, const std::string& body) {
        postResponses.push({status, body});
    }
};
```

`tests/fakes/fake_http_server.h`:
```cpp
// ABOUTME: Records registered routes and simulates incoming HTTP requests
// ABOUTME: Call simulateRequest() in tests to trigger route handlers
#pragma once

#include "platform/http_server.h"
#include <map>
#include <string>

class FakeHttpServer : public HttpServer {
public:
    struct Route {
        std::string method;
        RouteHandler handler;
    };
    std::map<std::string, Route> routes;
    bool started = false;
    uint16_t port = 0;

    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override {
        routes[path] = {method, handler};
    }

    void handleClient() override {}

    void begin(uint16_t p = 80) override {
        started = true;
        port = p;
    }

    HttpResponse simulateRequest(const std::string& fullPath,
                                 const std::string& method = "GET",
                                 const std::string& body = "") {
        // Split path and query string
        std::string path = fullPath;
        std::map<std::string, std::string> params;
        auto qPos = fullPath.find('?');
        if (qPos != std::string::npos) {
            path = fullPath.substr(0, qPos);
            std::string query = fullPath.substr(qPos + 1);
            size_t pos = 0;
            while (pos < query.size()) {
                size_t ampPos = query.find('&', pos);
                std::string pair = query.substr(pos,
                    ampPos == std::string::npos ? std::string::npos : ampPos - pos);
                auto eqPos = pair.find('=');
                if (eqPos != std::string::npos) {
                    params[pair.substr(0, eqPos)] = pair.substr(eqPos + 1);
                }
                pos = (ampPos == std::string::npos) ? query.size() : ampPos + 1;
            }
        }

        auto it = routes.find(path);
        if (it == routes.end()) return {404, "Not found"};
        if (it->second.method != method) return {405, "Method not allowed"};
        HttpRequest req;
        req.method = method;
        req.path = path;
        req.body = body;
        req.params = params;
        return it->second.handler(req);
    }
};
```

`tests/fakes/fake_task_runner.h`:
```cpp
// ABOUTME: Captures created tasks for testing; does not actually run them
// ABOUTME: Call runAllTasks() to execute captured tasks synchronously
#pragma once

#include "platform/task_runner.h"
#include <vector>

class FakeTaskRunner : public TaskRunner {
public:
    struct Task {
        std::function<void()> fn;
        std::string name;
        int core;
        int priority;
    };
    std::vector<Task> tasks;
    uint32_t delayedMs = 0;

    void createTask(std::function<void()> fn, const char* name,
                    int core, int priority) override {
        tasks.push_back({fn, name, core, priority});
    }

    void delay(uint32_t ms) override { delayedMs += ms; }

    void runAllTasks() {
        for (auto& t : tasks) t.fn();
    }
};
```

`tests/fakes/fake_log.h`:
```cpp
// ABOUTME: Captures log messages for assertion in tests
// ABOUTME: Stores messages in a vector; no output by default
#pragma once

#include "platform/log.h"
#include <vector>
#include <string>

struct LogEntry {
    LogLevel level;
    std::string tag;
    std::string message;
};

class FakeLog : public Log {
public:
    std::vector<LogEntry> entries;

    void log(LogLevel level, const char* tag, const char* message) override {
        entries.push_back({level, tag, message});
    }

    bool hasError() const {
        for (const auto& e : entries)
            if (e.level == LogLevel::ERROR) return true;
        return false;
    }
};
```

**Step 2: Add a compilation test for fakes**

Add to `tests/unit/types_compile_test.cpp`:
```cpp
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_display.h"
#include "fakes/fake_input.h"
#include "fakes/fake_network.h"
#include "fakes/fake_http_server.h"
#include "fakes/fake_task_runner.h"
#include "fakes/fake_log.h"

TEST(FakesCompile, AllFakesCompile) {
    FakeStorage storage;
    FakeClock clock;
    FakeDisplay display;
    FakeInput input;
    FakeNetwork network;
    FakeHttpServer httpServer;
    FakeTaskRunner taskRunner;
    FakeLog log;
    SUCCEED();
}
```

Run: `cd tests && make clean && make test`
Expected: All tests pass.

**Step 3: Commit**

```bash
git add -A && git commit -m "Add test fakes for all platform abstractions"
```

---

### Task 4: ConfigService

**Files:**
- Create: `services/config_service.h`
- Create: `services/config_service.cpp`
- Create: `tests/unit/config_service_test.cpp`

**Step 1: Write failing tests**

`tests/unit/config_service_test.cpp`:
```cpp
// ABOUTME: Tests for ConfigService — typed access to persistent configuration
// ABOUTME: Covers defaults, getters/setters, bin type serialisation, isConfigured
#include <gtest/gtest.h>
#include "fakes/fake_storage.h"
#include "fakes/fake_log.h"
#include "services/config_service.h"

class ConfigServiceTest : public ::testing::Test {
protected:
    FakeStorage storage;
    FakeLog log;
    ConfigService config{storage, log};
};

TEST_F(ConfigServiceTest, DefaultWifiCredentials) {
    EXPECT_EQ(config.getWifiSSID(), "");
    EXPECT_EQ(config.getWifiPassword(), "");
}

TEST_F(ConfigServiceTest, SetAndGetWifiCredentials) {
    config.setWifiSSID("MyNetwork");
    config.setWifiPassword("secret123");
    EXPECT_EQ(config.getWifiSSID(), "MyNetwork");
    EXPECT_EQ(config.getWifiPassword(), "secret123");
}

TEST_F(ConfigServiceTest, DefaultCalendarId) {
    EXPECT_EQ(config.getCalendarId(), "primary");
}

TEST_F(ConfigServiceTest, SetAndGetCalendarId) {
    config.setCalendarId("abc@group.calendar.google.com");
    EXPECT_EQ(config.getCalendarId(), "abc@group.calendar.google.com");
}

TEST_F(ConfigServiceTest, DefaultResetHour) {
    EXPECT_EQ(config.getResetHour(), 3);
}

TEST_F(ConfigServiceTest, SetAndGetResetHour) {
    config.setResetHour(5);
    EXPECT_EQ(config.getResetHour(), 5);
}

TEST_F(ConfigServiceTest, DefaultTimezone) {
    EXPECT_EQ(config.getTimezone(), "Europe/London");
}

TEST_F(ConfigServiceTest, SetAndGetTimezone) {
    config.setTimezone("America/New_York");
    EXPECT_EQ(config.getTimezone(), "America/New_York");
}

TEST_F(ConfigServiceTest, DefaultBinTypes) {
    auto types = config.getBinTypes();
    ASSERT_EQ(types.size(), 2u);
    EXPECT_EQ(types[0].name, "recycling");
    EXPECT_EQ(types[0].pattern, "(recycling)");
    EXPECT_EQ(types[1].name, "rubbish");
    EXPECT_EQ(types[1].pattern, "(rubbish)");
}

TEST_F(ConfigServiceTest, SetAndGetBinTypes) {
    std::vector<BinType> custom = {
        {"garden", "(garden)", Colour(0, 128, 0)},
    };
    config.setBinTypes(custom);
    auto result = config.getBinTypes();
    ASSERT_EQ(result.size(), 1u);
    EXPECT_EQ(result[0].name, "garden");
    EXPECT_EQ(result[0].pattern, "(garden)");
    EXPECT_EQ(result[0].colour, Colour(0, 128, 0));
}

TEST_F(ConfigServiceTest, IsConfiguredRequiresAll) {
    EXPECT_FALSE(config.isConfigured());

    config.setWifiSSID("net");
    config.setWifiPassword("pass");
    EXPECT_FALSE(config.isConfigured());  // still missing oauth

    storage.putString("oauth_refresh_token", "tok");
    EXPECT_TRUE(config.isConfigured());  // wifi + oauth + calendar_id has default
}

TEST_F(ConfigServiceTest, PersistsToStorage) {
    config.setWifiSSID("net");
    // Create a new ConfigService reading from the same storage
    ConfigService config2(storage, log);
    EXPECT_EQ(config2.getWifiSSID(), "net");
}
```

**Step 2: Run tests to verify failure**

Update `tests/Makefile` REWRITE_TEST_SRCS and REWRITE_IMPL_SRCS:
```
REWRITE_TEST_SRCS = unit/types_compile_test.cpp \
                    unit/config_service_test.cpp

REWRITE_IMPL_SRCS = ../services/config_service.cpp
```

Run: `cd tests && make clean && make test-rewrite`
Expected: FAIL — `config_service.h` not found.

**Step 3: Implement ConfigService**

`services/config_service.h`:
```cpp
// ABOUTME: Typed access to persistent configuration with defaults
// ABOUTME: Wraps Storage with named getters/setters and bin type serialisation
#pragma once

#include "platform/storage.h"
#include "platform/log.h"
#include "app/bin_type.h"
#include <string>
#include <vector>

class ConfigService {
public:
    ConfigService(Storage& storage, Log& log);

    std::string getWifiSSID() const;
    void setWifiSSID(const std::string& ssid);

    std::string getWifiPassword() const;
    void setWifiPassword(const std::string& password);

    std::string getCalendarId() const;
    void setCalendarId(const std::string& id);

    int getResetHour() const;
    void setResetHour(int hour);

    std::string getTimezone() const;
    void setTimezone(const std::string& tz);

    std::vector<BinType> getBinTypes() const;
    void setBinTypes(const std::vector<BinType>& types);

    bool isConfigured() const;

private:
    Storage& storage_;

    static const char* KEY_WIFI_SSID;
    static const char* KEY_WIFI_PASSWORD;
    static const char* KEY_CALENDAR_ID;
    static const char* KEY_RESET_HOUR;
    static const char* KEY_TIMEZONE;
    static const char* KEY_BIN_TYPES;
    static const char* KEY_OAUTH_REFRESH_TOKEN;

    static const char* DEFAULT_BIN_TYPES_JSON;
};
```

`services/config_service.cpp`:
```cpp
// ABOUTME: ConfigService implementation with JSON serialisation for bin types
// ABOUTME: All values stored as strings via the Storage interface
#include "config_service.h"
#include <sstream>

const char* ConfigService::KEY_WIFI_SSID = "wifi_ssid";
const char* ConfigService::KEY_WIFI_PASSWORD = "wifi_password";
const char* ConfigService::KEY_CALENDAR_ID = "calendar_id";
const char* ConfigService::KEY_RESET_HOUR = "reset_hour";
const char* ConfigService::KEY_TIMEZONE = "timezone";
const char* ConfigService::KEY_BIN_TYPES = "bin_types";
const char* ConfigService::KEY_OAUTH_REFRESH_TOKEN = "oauth_refresh_token";

const char* ConfigService::DEFAULT_BIN_TYPES_JSON =
    R"([{"name":"recycling","pattern":"(recycling)","r":0,"g":255,"b":0},)"
    R"({"name":"rubbish","pattern":"(rubbish)","r":255,"g":0,"b":0}])";

ConfigService::ConfigService(Storage& storage, Log& log) : storage_(storage) {
    // Log is stored for future use; not used in current implementation
    (void)log;
}

std::string ConfigService::getWifiSSID() const {
    return storage_.getString(KEY_WIFI_SSID);
}

void ConfigService::setWifiSSID(const std::string& ssid) {
    storage_.putString(KEY_WIFI_SSID, ssid);
}

std::string ConfigService::getWifiPassword() const {
    return storage_.getString(KEY_WIFI_PASSWORD);
}

void ConfigService::setWifiPassword(const std::string& password) {
    storage_.putString(KEY_WIFI_PASSWORD, password);
}

std::string ConfigService::getCalendarId() const {
    return storage_.getString(KEY_CALENDAR_ID, "primary");
}

void ConfigService::setCalendarId(const std::string& id) {
    storage_.putString(KEY_CALENDAR_ID, id);
}

int ConfigService::getResetHour() const {
    std::string val = storage_.getString(KEY_RESET_HOUR, "3");
    return std::stoi(val);
}

void ConfigService::setResetHour(int hour) {
    storage_.putString(KEY_RESET_HOUR, std::to_string(hour));
}

std::string ConfigService::getTimezone() const {
    return storage_.getString(KEY_TIMEZONE, "Europe/London");
}

void ConfigService::setTimezone(const std::string& tz) {
    storage_.putString(KEY_TIMEZONE, tz);
}

// Minimal JSON parsing for bin types — avoids pulling in a JSON library.
// Format: [{"name":"...","pattern":"...","r":N,"g":N,"b":N}, ...]
static std::vector<BinType> parseBinTypesJson(const std::string& json) {
    std::vector<BinType> result;
    size_t pos = 0;
    while ((pos = json.find("{", pos)) != std::string::npos) {
        BinType bt;
        // Extract string fields
        auto extractString = [&](const std::string& key) -> std::string {
            std::string needle = "\"" + key + "\":\"";
            size_t start = json.find(needle, pos);
            if (start == std::string::npos) return "";
            start += needle.length();
            size_t end = json.find("\"", start);
            if (end == std::string::npos) return "";
            return json.substr(start, end - start);
        };
        auto extractInt = [&](const std::string& key) -> int {
            std::string needle = "\"" + key + "\":";
            size_t start = json.find(needle, pos);
            if (start == std::string::npos) return 0;
            start += needle.length();
            return std::stoi(json.substr(start));
        };

        bt.name = extractString("name");
        bt.pattern = extractString("pattern");
        bt.colour = Colour(extractInt("r"), extractInt("g"), extractInt("b"));

        size_t objEnd = json.find("}", pos);
        if (objEnd == std::string::npos) break;
        pos = objEnd + 1;

        if (!bt.name.empty()) result.push_back(bt);
    }
    return result;
}

static std::string serialiseBinTypesJson(const std::vector<BinType>& types) {
    std::ostringstream ss;
    ss << "[";
    for (size_t i = 0; i < types.size(); i++) {
        if (i > 0) ss << ",";
        ss << "{\"name\":\"" << types[i].name
           << "\",\"pattern\":\"" << types[i].pattern
           << "\",\"r\":" << (int)types[i].colour.r
           << ",\"g\":" << (int)types[i].colour.g
           << ",\"b\":" << (int)types[i].colour.b << "}";
    }
    ss << "]";
    return ss.str();
}

std::vector<BinType> ConfigService::getBinTypes() const {
    std::string json = storage_.getString(KEY_BIN_TYPES, DEFAULT_BIN_TYPES_JSON);
    return parseBinTypesJson(json);
}

void ConfigService::setBinTypes(const std::vector<BinType>& types) {
    storage_.putString(KEY_BIN_TYPES, serialiseBinTypesJson(types));
}

bool ConfigService::isConfigured() const {
    return !getWifiSSID().empty() &&
           !getWifiPassword().empty() &&
           !storage_.getString(KEY_OAUTH_REFRESH_TOKEN).empty();
}
```

**Step 4: Run tests to verify they pass**

Run: `cd tests && make clean && make test`
Expected: All rewrite tests pass + all legacy tests pass.

**Step 5: Commit**

```bash
git add -A && git commit -m "Add ConfigService with bin type serialisation"
```

---

### Task 5: AuthService

**Files:**
- Create: `services/auth_service.h`
- Create: `services/auth_service.cpp`
- Create: `tests/unit/auth_service_test.cpp`

**Step 1: Write failing tests**

`tests/unit/auth_service_test.cpp`:
```cpp
// ABOUTME: Tests for AuthService — OAuth2 token lifecycle
// ABOUTME: Covers token refresh, expiry, auth flow, and missing credentials
#include <gtest/gtest.h>
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "services/auth_service.h"

class AuthServiceTest : public ::testing::Test {
protected:
    FakeNetwork network;
    FakeStorage storage;
    FakeClock clock;
    FakeLog log;
    AuthService auth{network, storage, clock, log, "client_id", "client_secret", "https://redirect"};
};

TEST_F(AuthServiceTest, NotAuthorisedWhenNoRefreshToken) {
    EXPECT_FALSE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, AuthorisedWhenRefreshTokenExists) {
    storage.putString("oauth_refresh_token", "tok123");
    EXPECT_TRUE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, GetAccessTokenReturnsEmptyWhenNotAuthorised) {
    EXPECT_EQ(auth.getAccessToken(), "");
}

TEST_F(AuthServiceTest, GetAccessTokenRefreshesWhenExpired) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    network.enqueuePost(200,
        R"({"access_token":"new_access","expires_in":3600})");

    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "new_access");
    EXPECT_EQ(network.requests.size(), 1u);
    EXPECT_EQ(network.requests[0].method, "POST");
}

TEST_F(AuthServiceTest, GetAccessTokenReturnsCachedWhenValid) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200,
        R"({"access_token":"cached","expires_in":3600})");

    auth.getAccessToken();  // first call refreshes
    clock.utcTime = 2000;   // still within 3600s expiry
    std::string token = auth.getAccessToken();  // second call uses cache
    EXPECT_EQ(token, "cached");
    EXPECT_EQ(network.requests.size(), 1u);  // only one HTTP call
}

TEST_F(AuthServiceTest, GetAccessTokenRefreshesWhenCacheExpires) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200, R"({"access_token":"first","expires_in":3600})");
    network.enqueuePost(200, R"({"access_token":"second","expires_in":3600})");

    auth.getAccessToken();
    clock.utcTime = 5000;  // past 1000 + 3600 = 4600 expiry
    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "second");
    EXPECT_EQ(network.requests.size(), 2u);
}

TEST_F(AuthServiceTest, PersistsTokensToStorage) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200,
        R"({"access_token":"persisted","expires_in":3600})");

    auth.getAccessToken();
    EXPECT_EQ(storage.getString("oauth_access_token"), "persisted");
    EXPECT_EQ(storage.getString("oauth_token_expiry"), "4600");
}

TEST_F(AuthServiceTest, HandleCallbackStoresRefreshToken) {
    network.enqueuePost(200,
        R"({"access_token":"at","refresh_token":"rt","expires_in":3600})");

    bool ok = auth.handleCallback("auth_code_123");
    EXPECT_TRUE(ok);
    EXPECT_EQ(storage.getString("oauth_refresh_token"), "rt");
    EXPECT_TRUE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, HandleCallbackReturnsFalseOnError) {
    network.enqueuePost(400, R"({"error":"invalid_grant"})");

    bool ok = auth.handleCallback("bad_code");
    EXPECT_FALSE(ok);
    EXPECT_FALSE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, StartAuthFlowReturnsUrlWithEncodedState) {
    std::string url = auth.startAuthFlow("192.168.4.1");
    EXPECT_NE(url.find("client_id="), std::string::npos);
    // state param should be URL-encoded (& becomes %26, = becomes %3D, / becomes %2F)
    EXPECT_NE(url.find("state=device_ip"), std::string::npos);
    EXPECT_NE(url.find("callback_path"), std::string::npos);
    // Verify the whole thing is URL-encoded (no raw & inside state value)
    auto statePos = url.find("state=");
    auto nextParam = url.find("&", statePos);
    std::string stateValue = url.substr(statePos + 6,
        nextParam == std::string::npos ? std::string::npos : nextParam - statePos - 6);
    // The encoded state should not contain raw '&' or '/'
    EXPECT_EQ(stateValue.find("&"), std::string::npos);
    EXPECT_EQ(stateValue.find("/"), std::string::npos);
}
```

**Step 2: Run tests to verify failure**

Update `tests/Makefile`:
```
REWRITE_TEST_SRCS = unit/types_compile_test.cpp \
                    unit/config_service_test.cpp \
                    unit/auth_service_test.cpp

REWRITE_IMPL_SRCS = ../services/config_service.cpp \
                    ../services/auth_service.cpp
```

Run: `cd tests && make clean && make test-rewrite`
Expected: FAIL — `auth_service.h` not found.

**Step 3: Implement AuthService**

`services/auth_service.h`:
```cpp
// ABOUTME: Manages Google OAuth2 token lifecycle
// ABOUTME: Handles token refresh, caching, auth code exchange, and storage
#pragma once

#include "platform/network.h"
#include "platform/storage.h"
#include "platform/clock.h"
#include "platform/log.h"
#include <string>

class AuthService {
public:
    AuthService(Network& network, Storage& storage, Clock& clock, Log& log,
                const std::string& clientId, const std::string& clientSecret,
                const std::string& redirectUri);

    std::string getAccessToken();
    std::string startAuthFlow(const std::string& deviceIp);
    bool handleCallback(const std::string& code);
    bool isAuthorised() const;

private:
    Network& network_;
    Storage& storage_;
    Clock& clock_;
    std::string clientId_;
    std::string clientSecret_;
    std::string redirectUri_;

    bool refreshAccessToken();

    static const char* KEY_ACCESS_TOKEN;
    static const char* KEY_TOKEN_EXPIRY;
    static const char* KEY_REFRESH_TOKEN;

    static const char* TOKEN_ENDPOINT;
    static const char* AUTH_ENDPOINT;
    static const char* SCOPE;
};
```

`services/auth_service.cpp`:
```cpp
// ABOUTME: OAuth2 implementation — exchanges codes, refreshes tokens, caches results
// ABOUTME: All HTTP goes through the Network abstraction
#include "auth_service.h"
#include <sstream>
#include <iomanip>
#include <cctype>

const char* AuthService::TOKEN_ENDPOINT = "https://oauth2.googleapis.com/token";
const char* AuthService::AUTH_ENDPOINT = "https://accounts.google.com/o/oauth2/v2/auth";
const char* AuthService::SCOPE = "https://www.googleapis.com/auth/calendar.readonly";

AuthService::AuthService(Network& network, Storage& storage, Clock& clock,
                         Log& log, const std::string& clientId,
                         const std::string& clientSecret,
                         const std::string& redirectUri)
    : network_(network), storage_(storage), clock_(clock),
      clientId_(clientId), clientSecret_(clientSecret), redirectUri_(redirectUri) {
    (void)log;
}

const char* AuthService::KEY_ACCESS_TOKEN = "oauth_access_token";
const char* AuthService::KEY_TOKEN_EXPIRY = "oauth_token_expiry";
const char* AuthService::KEY_REFRESH_TOKEN = "oauth_refresh_token";

bool AuthService::isAuthorised() const {
    return !storage_.getString(KEY_REFRESH_TOKEN).empty();
}

std::string AuthService::getAccessToken() {
    if (!isAuthorised()) return "";

    // Check persisted token first
    std::string cached = storage_.getString(KEY_ACCESS_TOKEN);
    std::string expiryStr = storage_.getString(KEY_TOKEN_EXPIRY, "0");
    time_t expiry = std::stol(expiryStr);
    if (!cached.empty() && clock_.now() < expiry) {
        return cached;
    }

    if (refreshAccessToken()) {
        return storage_.getString(KEY_ACCESS_TOKEN);
    }
    return "";
}

bool AuthService::refreshAccessToken() {
    std::string refreshToken = storage_.getString(KEY_REFRESH_TOKEN);
    if (refreshToken.empty()) return false;

    std::string body = "client_id=" + clientId_ +
                       "&client_secret=" + clientSecret_ +
                       "&refresh_token=" + refreshToken +
                       "&grant_type=refresh_token";

    Headers headers = {{"Content-Type", "application/x-www-form-urlencoded"}};
    HttpResponse resp = network_.post(TOKEN_ENDPOINT, body, headers);

    if (resp.statusCode != 200) return false;

    // Minimal JSON extraction
    auto extractString = [&](const std::string& key) -> std::string {
        std::string needle = "\"" + key + "\":\"";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return "";
        start += needle.length();
        size_t end = resp.body.find("\"", start);
        return resp.body.substr(start, end - start);
    };
    auto extractInt = [&](const std::string& key) -> int {
        std::string needle = "\"" + key + "\":";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return 0;
        start += needle.length();
        return std::stoi(resp.body.substr(start));
    };

    std::string accessToken = extractString("access_token");
    int expiresIn = extractInt("expires_in");
    time_t expiry = clock_.now() + expiresIn;

    storage_.putString(KEY_ACCESS_TOKEN, accessToken);
    storage_.putString(KEY_TOKEN_EXPIRY, std::to_string(expiry));

    return !accessToken.empty();
}

bool AuthService::handleCallback(const std::string& code) {
    std::string body = "code=" + code +
                       "&client_id=" + clientId_ +
                       "&client_secret=" + clientSecret_ +
                       "&redirect_uri=" + redirectUri_ +
                       "&grant_type=authorization_code";

    Headers headers = {{"Content-Type", "application/x-www-form-urlencoded"}};
    HttpResponse resp = network_.post(TOKEN_ENDPOINT, body, headers);

    if (resp.statusCode != 200) return false;

    auto extractString = [&](const std::string& key) -> std::string {
        std::string needle = "\"" + key + "\":\"";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return "";
        start += needle.length();
        size_t end = resp.body.find("\"", start);
        return resp.body.substr(start, end - start);
    };
    auto extractInt = [&](const std::string& key) -> int {
        std::string needle = "\"" + key + "\":";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return 0;
        start += needle.length();
        return std::stoi(resp.body.substr(start));
    };

    std::string refreshToken = extractString("refresh_token");
    std::string accessToken = extractString("access_token");
    int expiresIn = extractInt("expires_in");
    time_t expiry = clock_.now() + expiresIn;

    if (!refreshToken.empty()) {
        storage_.putString(KEY_REFRESH_TOKEN, refreshToken);
    }
    if (!accessToken.empty()) {
        storage_.putString(KEY_ACCESS_TOKEN, accessToken);
        storage_.putString(KEY_TOKEN_EXPIRY, std::to_string(expiry));
    }

    return !refreshToken.empty() && !accessToken.empty();
}

// URL-encode a string for use in query parameters
static std::string urlEncode(const std::string& value) {
    std::ostringstream encoded;
    encoded.fill('0');
    encoded << std::hex;
    for (char c : value) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded << c;
        } else {
            encoded << '%' << std::setw(2) << std::uppercase << (int)(unsigned char)c;
        }
    }
    return encoded.str();
}

std::string AuthService::startAuthFlow(const std::string& deviceIp) {
    // The cloud function expects a state param with device_ip and callback_path.
    // It redirects the browser back to http://<device_ip>/oauth_callback?code=...
    std::string state = "device_ip=" + deviceIp + "&callback_path=/oauth_callback";
    return std::string(AUTH_ENDPOINT) +
           "?client_id=" + urlEncode(clientId_) +
           "&redirect_uri=" + urlEncode(redirectUri_) +
           "&response_type=code" +
           "&scope=" + urlEncode(SCOPE) +
           "&access_type=offline" +
           "&prompt=consent" +
           "&state=" + urlEncode(state);
}
```

Note: The JSON parsing helper is duplicated between ConfigService and
AuthService. After both are working, extract a shared `json_utils.h` helper to
remove duplication.

**Step 4: Run tests to verify they pass**

Run: `cd tests && make clean && make test`
Expected: All tests pass.

**Step 5: Commit**

```bash
git add -A && git commit -m "Add AuthService with OAuth2 token lifecycle"
```

---

### Task 6: Extract shared JSON helpers

**Files:**
- Create: `services/json_utils.h`
- Modify: `services/config_service.cpp`
- Modify: `services/auth_service.cpp`

The JSON extraction code is duplicated between ConfigService and AuthService.
Extract it into a shared header.

**Step 1: Create json_utils.h**

```cpp
// ABOUTME: Minimal JSON extraction helpers for parsing API responses
// ABOUTME: Avoids pulling in a full JSON library for simple key-value extraction
#pragma once

#include <string>
#include <cstdlib>

namespace json {

inline std::string extractString(const std::string& json, const std::string& key,
                                 size_t searchFrom = 0) {
    std::string needle = "\"" + key + "\":\"";
    size_t start = json.find(needle, searchFrom);
    if (start == std::string::npos) return "";
    start += needle.length();
    size_t end = json.find("\"", start);
    if (end == std::string::npos) return "";
    return json.substr(start, end - start);
}

inline int extractInt(const std::string& json, const std::string& key,
                      size_t searchFrom = 0) {
    std::string needle = "\"" + key + "\":";
    size_t start = json.find(needle, searchFrom);
    if (start == std::string::npos) return 0;
    start += needle.length();
    return std::stoi(json.substr(start));
}

}  // namespace json
```

**Step 2: Refactor ConfigService and AuthService to use json_utils**

Replace the lambda-based extraction in both files with calls to
`json::extractString()` and `json::extractInt()`.

**Step 3: Run tests to verify they still pass**

Run: `cd tests && make clean && make test`
Expected: All tests pass (no behaviour change).

**Step 4: Commit**

```bash
git add -A && git commit -m "Extract shared JSON helpers from services"
```

---

### Task 7: CalendarService

**Files:**
- Create: `services/calendar_service.h`
- Create: `services/calendar_service.cpp`
- Create: `tests/unit/calendar_service_test.cpp`

**Step 1: Write failing tests**

`tests/unit/calendar_service_test.cpp`:
```cpp
// ABOUTME: Tests for CalendarService — calendar API queries and bin matching
// ABOUTME: Covers checkToday pattern matching, multiple bins, errors, listCalendars
#include <gtest/gtest.h>
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "services/calendar_service.h"
#include "services/auth_service.h"
#include "services/config_service.h"

class CalendarServiceTest : public ::testing::Test {
protected:
    FakeNetwork network;
    FakeStorage storage;
    FakeClock clock;
    FakeLog log;
    AuthService auth{network, storage, clock, log, "cid", "cs", "https://redir"};
    ConfigService config{storage, log};
    CalendarService calendar{network, auth, config, clock, log};

    void authorise() {
        storage.putString("oauth_refresh_token", "rt");
        network.enqueuePost(200, R"({"access_token":"at","expires_in":3600})");
    }
};

TEST_F(CalendarServiceTest, ReturnsEmptyWhenNotAuthorised) {
    auto result = calendar.checkToday();
    EXPECT_FALSE(result.success);
}

TEST_F(CalendarServiceTest, MatchesRecyclingEvent) {
    authorise();
    network.enqueueGet(200, R"({"items":[{"summary":"Put out bins (recycling)"}]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "recycling");
}

TEST_F(CalendarServiceTest, MatchesRubbishEvent) {
    authorise();
    network.enqueueGet(200, R"({"items":[{"summary":"Bins (rubbish)"}]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "rubbish");
}

TEST_F(CalendarServiceTest, MatchesMultipleBins) {
    authorise();
    network.enqueueGet(200,
        R"({"items":[{"summary":"(recycling)"},{"summary":"(rubbish)"}]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 2u);
}

TEST_F(CalendarServiceTest, NoMatchReturnsEmptyList) {
    authorise();
    network.enqueueGet(200, R"({"items":[{"summary":"Dentist appointment"}]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 0u);
}

TEST_F(CalendarServiceTest, EmptyCalendarReturnsEmptyList) {
    authorise();
    network.enqueueGet(200, R"({"items":[]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 0u);
}

TEST_F(CalendarServiceTest, ApiErrorReturnsFailure) {
    authorise();
    network.enqueueGet(500, "Internal Server Error");

    auto result = calendar.checkToday();
    EXPECT_FALSE(result.success);
}

TEST_F(CalendarServiceTest, UsesConfiguredBinTypes) {
    authorise();
    config.setBinTypes({{"garden", "(garden waste)", Colour(0, 128, 0)}});
    network.enqueueGet(200, R"({"items":[{"summary":"(garden waste)"}]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "garden");
}

TEST_F(CalendarServiceTest, ListCalendarsReturnsCalendars) {
    authorise();
    network.enqueueGet(200,
        R"({"items":[{"id":"cal1","summary":"My Calendar"},{"id":"cal2","summary":"Bins"}]})");

    auto result = calendar.listCalendars();
    ASSERT_EQ(result.size(), 2u);
    EXPECT_EQ(result[0].first, "cal1");
    EXPECT_EQ(result[0].second, "My Calendar");
    EXPECT_EQ(result[1].first, "cal2");
    EXPECT_EQ(result[1].second, "Bins");
}
```

**Step 2: Run tests to verify failure**

Update `tests/Makefile` to add calendar_service sources.

Run: `cd tests && make clean && make test-rewrite`
Expected: FAIL.

**Step 3: Implement CalendarService**

`services/calendar_service.h`:
```cpp
// ABOUTME: Checks Google Calendar for bin collection events
// ABOUTME: Matches event titles against configured bin type patterns
#pragma once

#include "platform/network.h"
#include "platform/clock.h"
#include "platform/log.h"
#include "services/auth_service.h"
#include "services/config_service.h"
#include "app/calendar_result.h"
#include <string>
#include <vector>
#include <utility>

class CalendarService {
public:
    CalendarService(Network& network, AuthService& auth,
                    ConfigService& config, Clock& clock, Log& log);

    CalendarResult checkToday();
    std::vector<std::pair<std::string, std::string>> listCalendars();

private:
    Network& network_;
    AuthService& auth_;
    ConfigService& config_;
    Clock& clock_;

    std::string buildEventsUrl() const;
};
```

`services/calendar_service.cpp` — implements:
- `checkToday()`: gets token via AuthService, queries Calendar API for today's
  events, matches each event summary against configured bin type patterns
  (case-insensitive `find()`), returns matching BinTypes.
- `listCalendars()`: gets token, queries the calendar list endpoint, returns
  id+summary pairs.
- `buildEventsUrl()`: constructs the Google Calendar events API URL with
  `timeMin`/`timeMax` for today using `Clock::localNow()`.

**Step 4: Run tests to verify they pass**

Run: `cd tests && make clean && make test`
Expected: All tests pass.

**Step 5: Commit**

```bash
git add -A && git commit -m "Add CalendarService with bin pattern matching"
```

---

### Task 8: Bindicator state machine

**Files:**
- Create: `app/state_provider.h`
- Create: `app/bindicator.h`
- Create: `app/bindicator.cpp`
- Create: `tests/unit/bindicator_new_test.cpp`

This is the core state machine — pure logic with no side effects beyond
updating internal state and writing to Storage.

**Step 1: Write failing tests**

`tests/unit/bindicator_new_test.cpp` — test cases covering:

- Starts in LOADING state
- `transitionTo(IDLE)` from LOADING succeeds
- `transitionTo(BIN_DUE)` stores the bin types
- `markBinsDone()` transitions from BIN_DUE to COMPLETED, records completion time
- `undoBinsDone()` transitions from COMPLETED back to BIN_DUE
- `markBinsDone()` in IDLE does nothing (no bins to mark)
- Error states: LOADING → ERROR_WIFI, ERROR_WIFI → LOADING
- `shouldReset()` returns true after the configured reset hour
- `shouldReset()` returns false before the reset hour
- State persists to storage and can be restored
- `getDueBins()` returns the bins set by BIN_DUE transition
- Implements `StateProvider` interface

**Step 2: Run tests to verify failure**

**Step 3: Implement Bindicator**

`app/state_provider.h`:
```cpp
// ABOUTME: Read-only interface for querying current device state
// ABOUTME: Implemented by Bindicator, consumed by WebServer
#pragma once

#include "state.h"
#include "bin_type.h"
#include <vector>

class StateProvider {
public:
    virtual BindicatorState getState() const = 0;
    virtual std::vector<BinType> getDueBins() const = 0;
    virtual ~StateProvider() = default;
};
```

`app/bindicator.h` and `app/bindicator.cpp` — the state machine class:
- Inherits from `StateProvider`
- Constructor takes `Clock&`, `ConfigService&`, `Storage&`
- `transitionTo(state, binTypes = {})` — validates, updates, persists
- `markBinsDone()` / `undoBinsDone()`
- `shouldReset()` — compares `Clock::localNow().hour` against reset hour
- `restore()` — reads persisted state from Storage on boot
- `getState()` / `getDueBins()` — StateProvider implementation

**Step 4: Run tests to verify they pass**

Run: `cd tests && make clean && make test`
Expected: All tests pass.

**Step 5: Commit**

```bash
git add -A && git commit -m "Add Bindicator state machine"
```

---

### Task 9: Renderer

**Files:**
- Create: `app/renderer.h`
- Create: `app/renderer.cpp`
- Create: `tests/unit/renderer_test.cpp`

The Renderer receives StateChange notifications and drives the Display. It owns
all animation logic (pulse, loading spinner, error indicator, bin image, etc.).

**Step 1: Write failing tests**

Tests should cover:
- LOADING state triggers loading animation (some pixels set)
- IDLE state clears the display
- BIN_DUE state sets pixels in the bin type's colour
- COMPLETED state shows the completion image
- ERROR states show the error indicator
- SETUP state shows the setup animation
- Multiple bin types cycle between colours
- `update()` called with no state change does not clear display

**Step 2: Run tests to verify failure**

**Step 3: Implement Renderer**

Port the animation logic from the current `animations.cpp`:
- Bitmap data (exclamation, bin image, complete image)
- Pulse brightness calculation (sine wave)
- Loading spinner (rotating dots)
- Per-state rendering

Key difference from current code: Renderer takes a `Display&` interface instead
of `DisplayHandler&`. Uses `setPixel(x, y, colour)` instead of
`setPixelColor(index, uint32_t)`. No static state — instance variables.

**Step 4: Run tests to verify they pass**

**Step 5: Commit**

```bash
git add -A && git commit -m "Add Renderer with animation logic"
```

---

### Task 10: WebServer service

**Files:**
- Create: `services/web_server.h`
- Create: `services/web_server.cpp`
- Create: `tests/unit/web_server_test.cpp`

Registers routes on the HttpServer abstraction. Provides setup UI and status
endpoints.

**Step 1: Write failing tests**

Tests using FakeHttpServer's `simulateRequest()`:
- GET `/status` returns JSON with current state
- GET `/api/calendars` returns calendar list
- POST `/api/wifi` sets WiFi credentials
- POST `/api/calendar` sets calendar ID
- GET `/api/config/bins` returns bin types
- POST `/api/config/bins` sets bin types
- GET `/oauth_callback?code=xxx` exchanges code via AuthService
- GET `/oauth` returns auth initiation page with correct auth URL
- GET `/` returns HTML page

The OAuth routes must match the cloud function contract: the cloud function
redirects the browser to `http://<device_ip>/oauth_callback?code=<code>`. The
WebServer registers a handler for `/oauth_callback` that calls
`AuthService::handleCallback(code)`. The `/oauth` route calls
`AuthService::startAuthFlow(deviceIp)` to generate the Google auth URL.

**Step 2: Run tests to verify failure**

**Step 3: Implement WebServer**

Route handlers delegate to the appropriate services. HTML generation for the
setup page can be ported from the current `setup_server_page_generation.cpp`
with modifications for the new bin type configuration UI.

**Step 4: Run tests to verify they pass**

**Step 5: Commit**

```bash
git add -A && git commit -m "Add WebServer service with setup and status routes"
```

---

### Task 11: Mailbox implementations

**Files:**
- Create: `platform/mailbox.h` (API definition)
- Create: `tests/fakes/fake_mailbox.h` (synchronous test implementation)

**Mailbox semantics (all implementations must follow):**
- `send(item)` — if the queue is full, the oldest item is silently dropped to
  make room. This is fire-and-forget for the producer. On ESP32 this uses
  `xQueueOverwrite`-style semantics for capacity-1 mailboxes and
  `xQueueSend` with `xQueueReceive` drain for larger ones.
- `receive(item, timeoutMs)` — blocks up to `timeoutMs` waiting for an item.
  Returns true if an item was received, false on timeout. In test fakes,
  blocking is not needed — returns immediately.

**Three implementations, one API:**

1. **Test fake** (`tests/fakes/fake_mailbox.h`): `std::queue<T>`, no threading.
   `send()` pushes, drops oldest if over capacity. `receive()` pops or returns
   false immediately.
2. **ESP32** (`platform_esp32/esp32_mailbox.h`): wraps `xQueueCreate`,
   `xQueueSend`, `xQueueReceive` with `pdMS_TO_TICKS(timeoutMs)`.
3. **Simulator** (`simulator/platform_simulator/sim_mailbox.h`): `std::queue<T>` +
   `std::mutex` + `std::condition_variable`. `receive()` uses
   `wait_for(timeoutMs)`.

The build system selects the implementation via include paths. `platform/mailbox.h`
is the API header that `#include`s the platform-specific one via a build define.

**Step 1: Write failing tests**

Test the test mailbox:
- `send()` then `receive()` returns the item
- `receive()` with empty mailbox and zero timeout returns false
- Multiple sends are received in FIFO order
- When over capacity, oldest item is dropped

**Step 2: Implement all three**

Create `platform/mailbox.h`, `tests/fakes/fake_mailbox.h`,
`platform_esp32/esp32_mailbox.h`, and `simulator/platform_simulator/sim_mailbox.h`.

**Step 3: Run tests**

**Step 4: Commit**

```bash
git add -A && git commit -m "Add Mailbox abstraction and test implementation"
```

---

### Task 12: App container

**Files:**
- Create: `app/app.h`
- Create: `app/app.cpp`
- Create: `tests/unit/app_test.cpp`

The App container wires everything together. This is the integration point.

**Step 1: Write failing tests (integration)**

Tests wire up all fakes and verify end-to-end flows:
- Boot with no config → enters SETUP state, AP started
- Boot with valid config → connects WiFi, syncs time, sets timezone, checks calendar → IDLE
- Calendar check finds bins → enters BIN_DUE, renderer notified
- Button press in BIN_DUE → enters COMPLETED
- Reset hour passes in COMPLETED → triggers re-check (not just IDLE)
- WiFi disconnects → enters ERROR_WIFI, AP started as fallback
- WiFi reconnects after ERROR_WIFI → AP stopped, resumes normal operation
- SETUP state keeps AP active even after STA connects
- Leaving SETUP with STA connected → AP stopped
- Timezone is applied from ConfigService on boot
- NTP sync happens before any calendar check

These tests exercise `App::setup()` and `App::loop()` with all services and
fakes wired together.

**Step 2: Run tests to verify failure**

**Step 3: Implement App**

`app/app.h` and `app/app.cpp`:
- Constructor takes all platform abstractions + mailboxes
- `setup()`:
  1. Creates ConfigService, reads timezone, calls `clock.setTimezone()`
  2. If WiFi credentials exist: `network.connect()`, `clock.syncTime()`,
     `network.startMDNS("bindicator")`
  3. If no credentials or connect fails: `network.startAP("Bindicator Setup")`
  4. Creates AuthService, CalendarService
  5. Creates Bindicator state machine
  6. If not fully configured: `transitionTo(SETUP)`, ensure AP is active
  7. Creates WebServer, registers routes, calls `httpServer.begin()`
  8. Creates Renderer
  9. Starts render task and calendar task
- `loop()`:
  1. Poll input for button events
  2. Read calendar mailbox for results → update state machine
  3. Check reset hour → trigger re-check if needed
  4. Check WiFi connectivity → enter/leave ERROR_WIFI, manage AP fallback
  5. Manage AP: active in SETUP and ERROR_WIFI, off otherwise
  6. Manage mDNS: start when STA connects, stop when STA disconnects
  7. `httpServer.handleClient()`
  7. Detect state changes → push to render mailbox

**Step 4: Run tests to verify they pass**

**Step 5: Commit**

```bash
git add -A && git commit -m "Add App container with full integration"
```

---

### Task 13: ESP32 platform implementations

**Files:**
- Create: `platform_esp32/esp32_display.h` and `.cpp`
- Create: `platform_esp32/esp32_network.h` and `.cpp`
- Create: `platform_esp32/esp32_http_server.h` and `.cpp`
- Create: `platform_esp32/esp32_storage.h` and `.cpp`
- Create: `platform_esp32/esp32_input.h` and `.cpp`
- Create: `platform_esp32/esp32_clock.h` and `.cpp`
- Create: `platform_esp32/esp32_task_runner.h` and `.cpp`
- Create: `platform_esp32/esp32_log.h` and `.cpp`
- Create: `platform_esp32/esp32_mailbox.h`

No unit tests for these — they wrap hardware APIs that can't run in test.
Verified by compiling with Arduino CLI.

**Step 1: Implement each platform class**

Port from existing code:
- `Esp32Display` wraps `Adafruit_NeoPixel` (from current `display_handler.cpp`)
- `Esp32Network` wraps `WiFi` + `HTTPClient` (from current `oauth_handler.cpp`
  and `calendar_handler.cpp`)
- `Esp32HttpServer` wraps Arduino `WebServer`
- `Esp32Storage` wraps `Preferences` (from current `config_manager.cpp`)
- `Esp32Input` wraps the button pin (from current `button_handler.cpp`)
- `Esp32Clock` wraps `configTime()` + `getLocalTime()` (from current
  `time_manager.cpp`)
- `Esp32TaskRunner` wraps `xTaskCreatePinnedToCore` (from current `tasks.cpp`)
- `Esp32Log` writes to `Serial`
- `Esp32Mailbox<T>` wraps FreeRTOS `xQueueCreate`/`xQueueSend`/`xQueueReceive`

**Step 2: Create the new bindicator.ino entry point**

Thin file: creates all ESP32 platform objects, creates mailboxes, creates App,
delegates `setup()` and `loop()`.

**Step 3: Update root Makefile**

Arduino CLI automatically compiles all `.cpp` files in the sketch directory and
its subdirectories. The new directories (`platform/`, `platform_esp32/`,
`services/`, `app/`) are subdirectories of the sketch root, so they are picked
up automatically. No special configuration needed.

The `simulator/platform_simulator/` directory lives under `simulator/` (not the
sketch root), so it is excluded from the Arduino build automatically.

The `tests/` directory must not contain `.cpp` files that Arduino CLI would try
to compile. The test fakes include platform headers — these compile under
`-DTESTING` but the Arduino build does not use that flag. Ensure test-only
files stay under `tests/` which Arduino CLI ignores (it skips directories
starting with `.` or named `test`/`tests`).

Add `--build-property "build.extra_flags=-DESP32_PLATFORM"` to the compile
command so ESP32-specific includes can be conditionally selected in
`platform/mailbox.h`:
```makefile
compile:
	@${CLI} -v compile --fqbn $(BOARD) \
	  --build-property "build.extra_flags=-DESP32_PLATFORM" $(SKETCH)
```

**Step 4: Verify it compiles**

Run: `make compile`
Expected: Arduino CLI compiles successfully (may not upload without hardware).

**Step 5: Commit**

```bash
git add -A && git commit -m "Add ESP32 platform implementations"
```

---

### Task 14: Simulator platform implementations

**Files:**
- Create: `simulator/platform_simulator/sim_display.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_network.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_http_server.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_storage.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_input.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_clock.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_task_runner.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_log.h` and `.cpp`
- Create: `simulator/platform_simulator/sim_mailbox.h`
- Create: `simulator/main.cpp` (new entry point)

Port from existing simulator code:
- `SimDisplay` wraps ncurses (from current `ncurses_display.cpp` /
  `terminal_display.cpp`)
- `SimNetwork` wraps curl for HTTP (from current `mocks/HTTPClient.cpp`)
- `SimHttpServer` — stub or lightweight socket server
- `SimStorage` reads/writes JSON file (from current `mocks/Preferences.cpp`)
- `SimInput` reads ncurses keyboard (from current `main.cpp` input handling)
- `SimClock` uses system time
- `SimTaskRunner` wraps pthreads
- `SimLog` writes to ncurses log panel or stderr
- `SimMailbox<T>` uses mutex + condition variable

**Step 1: Implement simulator platform classes**

**Step 2: Create simulator entry point**

`simulator/main.cpp` — same pattern as ESP32 entry point but with Sim classes.

**Step 3: Update simulator Makefile**

**Step 4: Verify it compiles and runs**

Run: `make simulator && make sim-run`
Expected: Simulator launches with ncurses UI.

**Step 5: Commit**

```bash
git add -A && git commit -m "Add simulator platform implementations"
```

---

### Task 15: Migration support

**Files:**
- Create: `platform_esp32/legacy_migration.h` and `.cpp`
- Modify: `platform_esp32/esp32_storage.h`

The legacy migration is ESP32-specific because it reads from ESP32 Preferences
namespaces (`system` and `oauth`) which the flat Storage abstraction cannot
access. This runs once at boot in the ESP32 entry point, before the App is
created.

**Step 1: Implement legacy_migration**

`platform_esp32/legacy_migration.h`:
```cpp
// ABOUTME: One-time migration of legacy Preferences keys to new flat Storage
// ABOUTME: Reads from old namespaces (system, oauth) and writes to Esp32Storage
#pragma once

class Esp32Storage;

void migrateLegacyPreferences(Esp32Storage& storage);
```

`platform_esp32/legacy_migration.cpp`:
- Opens Preferences with namespace `system`, reads `wifi_ssid`, `wifi_pass`,
  `calendar_id`, `state`, `completed_time`
- Opens Preferences with namespace `oauth`, reads `refresh_token`
- If new keys are empty but legacy keys exist, copies them:
  - `system:wifi_ssid` → `wifi_ssid`
  - `system:wifi_pass` → `wifi_password`
  - `system:calendar_id` → `calendar_id`
  - `system:state` → `device_state` (convert int to state string)
  - `system:completed_time` → `completed_at` (convert int to string)
  - `oauth:refresh_token` → `oauth_refresh_token`
- Sets a `migration_done` flag so it only runs once

**Step 2: Call migration from ESP32 entry point**

In `bindicator.ino`, call `migrateLegacyPreferences(storage)` after creating
Esp32Storage but before creating App.

**Step 3: Verify it compiles**

Run: `make compile`
Expected: Compiles (can't unit test as it uses real Preferences, but the logic
is simple reads and writes).

**Step 4: Commit**

```bash
git add -A && git commit -m "Add ESP32-specific legacy key migration"
```

---

### Task 16: Clean up old code

**Files:**
- Remove: old source files from root (bindicator.cpp, oauth_handler.cpp,
  calendar_handler.cpp, config_manager.cpp, etc.)
- Remove: old `tests/unit/` test files for old code
- Remove: old `tests/mocks/` directory
- Remove: old `simulator/mocks/` directory
- Modify: `tests/Makefile` — remove legacy target
- Modify: `tests/run_tests.sh` — point at rewrite runner only

**Step 1: Remove legacy code and tests**

Only do this once all new tests pass and the new code compiles for both ESP32
and simulator.

**Step 2: Verify**

Run: `cd tests && make clean && make test`
Expected: All rewrite tests pass. No legacy tests (removed).

Run: `make compile`
Expected: Arduino CLI compiles.

**Step 3: Commit**

```bash
git add -A && git commit -m "Remove legacy code and tests"
```

---

### Task 17: Update AGENTS.md

**Files:**
- Modify: `AGENTS.md`

Update the project documentation to reflect the new architecture: file
structure, build commands, component descriptions, testing strategy.

**Step 1: Rewrite AGENTS.md**

**Step 2: Commit**

```bash
git add AGENTS.md && git commit -m "Update project docs for new architecture"
```

---

## Task Dependency Summary

```
Task 1: Scaffold
  └→ Task 2: Types + interfaces
      └→ Task 3: Test fakes
          ├→ Task 4: ConfigService
          │   └→ Task 5: AuthService
          │       ├→ Task 6: JSON helpers (refactor)
          │       └→ Task 7: CalendarService
          ├→ Task 8: Bindicator state machine
          ├→ Task 9: Renderer
          ├→ Task 10: WebServer
          └→ Task 11: Mailbox
              └→ Task 12: App container (needs all above)
                  ├→ Task 13: ESP32 platform
                  ├→ Task 14: Simulator platform
                  └→ Task 15: Migration
                      └→ Task 16: Clean up old code
                          └→ Task 17: Update docs
```
