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
