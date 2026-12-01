// ABOUTME: ESP32 FreeRTOS task creation and delay
// ABOUTME: Wraps xTaskCreatePinnedToCore with std::function support
#include "src/platform_esp32/esp32_task_runner.h"

namespace bindicator {

void Esp32TaskRunner::taskTrampoline(void* param) {
    auto* fn = static_cast<std::function<void()>*>(param);
    (*fn)();
    delete fn;
    vTaskDelete(nullptr);
}

void Esp32TaskRunner::createTask(std::function<void()> fn,
                                  const char* name,
                                  int core, int priority) {
    auto* heapFn = new std::function<void()>(std::move(fn));
    BaseType_t res = xTaskCreatePinnedToCore(
        taskTrampoline,
        name,
        DEFAULT_STACK_SIZE,
        heapFn,
        priority,
        nullptr,
        core
    );
    if (res != pdPASS) {
        delete heapFn;
    }
}

void Esp32TaskRunner::delay(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

}  // namespace bindicator
