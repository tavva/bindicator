// ABOUTME: Simulator Mailbox using std::mutex and std::condition_variable
// ABOUTME: Thread-safe queue matching the ESP32 FreeRTOS Mailbox interface
#pragma once

#include <queue>
#include <mutex>
#include <condition_variable>
#include <cstddef>
#include <cstdint>

template <typename T>
class Mailbox {
public:
    explicit Mailbox(size_t capacity) : capacity_(capacity) {}

    void send(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.size() < capacity_) {
            queue_.push(item);
            cv_.notify_one();
        }
    }

    bool receive(T& item, uint32_t timeoutMs) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (timeoutMs == 0) {
            if (queue_.empty()) return false;
        } else {
            if (!cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                              [this] { return !queue_.empty(); })) {
                return false;
            }
        }
        item = queue_.front();
        queue_.pop();
        return true;
    }

private:
    size_t capacity_;
    std::queue<T> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;

    // Non-copyable
    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;
};
