// ABOUTME: ESP32 task runner wrapping FreeRTOS xTaskCreatePinnedToCore
// ABOUTME: Ported from tasks.cpp task creation patterns
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_TASK_RUNNER_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_TASK_RUNNER_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "src/platform/task_runner.h"

namespace bindicator {

class Esp32TaskRunner : public TaskRunner {
public:
    void createTask(std::function<void()> fn,
                    const char* name,
                    int core, int priority) override;
    void delay(uint32_t ms) override;

private:
    static const uint32_t DEFAULT_STACK_SIZE = 8192;

    static void taskTrampoline(void* param);
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_TASK_RUNNER_H
