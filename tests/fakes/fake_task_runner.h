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
