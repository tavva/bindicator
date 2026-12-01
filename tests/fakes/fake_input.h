// ABOUTME: Programmable button input sequence for testing
// ABOUTME: Returns events from a pre-loaded queue, NONE when empty
#pragma once

#include "src/platform/input.h"
#include <queue>

namespace bindicator {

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

}  // namespace bindicator
