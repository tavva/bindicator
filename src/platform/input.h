// ABOUTME: Abstract interface for physical button input
// ABOUTME: Debouncing and long-press detection live in the platform implementation
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_INPUT_H
#define BINDICATOR_SRC_PLATFORM_INPUT_H

namespace bindicator {

enum class InputEvent { NONE, SHORT_PRESS, LONG_PRESS };

class Input {
public:
    virtual InputEvent poll() = 0;
    virtual ~Input() = default;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_INPUT_H
