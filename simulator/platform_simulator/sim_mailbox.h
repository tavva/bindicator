// ABOUTME: Simulator Mailbox using std::mutex, std::condition_variable, and std::deque
// ABOUTME: Thread-safe queue matching ESP32 and FakeMailbox drop-oldest semantics
#pragma once

#include <deque>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace bindicator {

template <typename T>
class Mailbox {
public:
    explicit Mailbox(size_t capacity) : capacity_(capacity > 0 ? capacity : 1) {}

    void send(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        while (queue_.size() >= capacity_) {
            queue_.pop_front();
        }
        queue_.push_back(item);
        cv_.notify_one();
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
        item = std::move(queue_.front());
        queue_.pop_front();
        return true;
    }

private:
    size_t capacity_;
    std::deque<T> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;

    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;
};

}  // namespace bindicator
