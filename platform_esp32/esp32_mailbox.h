// ABOUTME: ESP32 Mailbox wrapping FreeRTOS queues for thread-safe messaging
// ABOUTME: Used for inter-task communication (calendar results, state changes)
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <cstddef>
#include <cstdint>

template <typename T>
class Mailbox {
public:
    explicit Mailbox(size_t capacity) {
        queue_ = xQueueCreate(capacity, sizeof(T));
    }

    ~Mailbox() {
        if (queue_) {
            vQueueDelete(queue_);
        }
    }

    void send(const T& item) {
        xQueueSend(queue_, &item, 0);
    }

    bool receive(T& item, uint32_t timeoutMs) {
        TickType_t ticks = (timeoutMs == 0) ? 0 : pdMS_TO_TICKS(timeoutMs);
        return xQueueReceive(queue_, &item, ticks) == pdTRUE;
    }

private:
    QueueHandle_t queue_ = nullptr;

    // Non-copyable
    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;
};
