// ABOUTME: pthread-based task runner for the simulator
// ABOUTME: Core and priority parameters are ignored on the desktop
#include "sim_task_runner.h"
#include <pthread.h>
#include <unistd.h>

namespace bindicator {

static void* taskTrampoline(void* param) {
    auto* fn = static_cast<std::function<void()>*>(param);
    (*fn)();
    delete fn;
    return nullptr;
}

void SimTaskRunner::createTask(std::function<void()> fn,
                                const char* /*name*/,
                                int /*core*/, int /*priority*/) {
    auto* heapFn = new std::function<void()>(std::move(fn));
    pthread_t thread;
    if (pthread_create(&thread, nullptr, taskTrampoline, heapFn) == 0) {
        pthread_detach(thread);
    } else {
        delete heapFn;
    }
}

void SimTaskRunner::delay(uint32_t ms) {
    usleep(ms * 1000);
}

}  // namespace bindicator
