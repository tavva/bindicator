// ABOUTME: Abstract interface for creating background tasks
// ABOUTME: Wraps FreeRTOS tasks on ESP32 or pthreads on simulator
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_TASK_RUNNER_H
#define BINDICATOR_SRC_PLATFORM_TASK_RUNNER_H

#include <functional>
#include <cstdint>

namespace bindicator {

class TaskRunner {
public:
    virtual void createTask(std::function<void()> fn,
                            const char* name,
                            int core, int priority) = 0;
    virtual void delay(uint32_t ms) = 0;
    virtual ~TaskRunner() = default;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_TASK_RUNNER_H
