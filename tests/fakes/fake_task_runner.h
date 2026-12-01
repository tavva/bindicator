// ABOUTME: Captures created tasks for testing; does not actually run them
// ABOUTME: Call runAllTasks() to execute pending captured tasks synchronously
#pragma once

#include "src/platform/task_runner.h"
#include <vector>
#include <string>

namespace bindicator {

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
        tasks.push_back({std::move(fn), name, core, priority});
    }

    void delay(uint32_t ms) override { delayedMs += ms; }

    void runAllTasks() {
        auto pending = std::move(tasks);
        tasks.clear();
        for (auto& t : pending) t.fn();
    }
};

}  // namespace bindicator
