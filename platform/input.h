// ABOUTME: Abstract interface for physical button input
// ABOUTME: Debouncing and long-press detection live in the platform implementation
#pragma once

enum class InputEvent { NONE, SHORT_PRESS, LONG_PRESS };

class Input {
public:
    virtual InputEvent poll() = 0;
    virtual ~Input() = default;
};
