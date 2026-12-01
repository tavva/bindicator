// ABOUTME: ESP32 Mailbox using FreeRTOS mutex, semaphore, and std::deque
// ABOUTME: Safe for non-trivially-copyable C++ types (std::vector, std::string)
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_MAILBOX_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_MAILBOX_H

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <deque>
#include <cstddef>
#include <cstdint>

namespace bindicator {

template <typename T>
class Mailbox {
public:
    explicit Mailbox(size_t capacity) : capacity_(capacity > 0 ? capacity : 1) {}

    ~Mailbox() {
        if (mutex_) vSemaphoreDelete(mutex_);
        if (dataReady_) vSemaphoreDelete(dataReady_);
    }

    void send(const T& item) {
        ensureInit();
        if (xSemaphoreTake(mutex_, portMAX_DELAY) == pdTRUE) {
            while (queue_.size() >= capacity_) {
                queue_.pop_front();
            }
            queue_.push_back(item);
            xSemaphoreGive(mutex_);
            xSemaphoreGive(dataReady_);
        }
    }

    bool receive(T& item, uint32_t timeoutMs) {
        ensureInit();
        TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(timeoutMs);

        while (true) {
            if (xSemaphoreTake(mutex_, portMAX_DELAY) == pdTRUE) {
                if (!queue_.empty()) {
                    item = std::move(queue_.front());
                    queue_.pop_front();
                    xSemaphoreGive(mutex_);
                    return true;
                }
                xSemaphoreGive(mutex_);
            }

            if (timeoutMs == 0) {
                return false;
            }

            TickType_t now = xTaskGetTickCount();
            if (static_cast<int32_t>(deadline - now) <= 0) {
                return false;
            }
            TickType_t remaining = deadline - now;
            if (xSemaphoreTake(dataReady_, remaining) != pdTRUE) {
                return false;
            }
        }
    }

private:
    size_t capacity_;
    std::deque<T> queue_;
    SemaphoreHandle_t mutex_ = nullptr;
    SemaphoreHandle_t dataReady_ = nullptr;

    void ensureInit() {
        if (!mutex_) {
            mutex_ = xSemaphoreCreateMutex();
        }
        if (!dataReady_) {
            dataReady_ = xSemaphoreCreateBinary();
        }
    }

    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_MAILBOX_H
