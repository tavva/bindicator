// ABOUTME: Simulator task runner using pthreads for background tasks
// ABOUTME: createTask spawns a detached thread; delay uses usleep
#pragma once

#include "src/platform/task_runner.h"

namespace bindicator {

class SimTaskRunner : public TaskRunner {
public:
    void createTask(std::function<void()> fn,
                    const char* name,
                    int core, int priority) override;
    void delay(uint32_t ms) override;
};

}  // namespace bindicator
