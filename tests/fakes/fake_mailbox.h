// ABOUTME: Synchronous single-threaded Mailbox for testing
// ABOUTME: Uses std::queue with capacity limit; drops oldest on overflow
#pragma once

#include <queue>
#include <cstddef>
#include <cstdint>

template <typename T>
class Mailbox {
public:
    explicit Mailbox(size_t capacity) : capacity_(capacity) {}

    void send(const T& item) {
        while (queue_.size() >= capacity_) {
            queue_.pop();
        }
        queue_.push(item);
    }

    bool receive(T& item, uint32_t /*timeoutMs*/) {
        if (queue_.empty()) {
            return false;
        }
        item = queue_.front();
        queue_.pop();
        return true;
    }

private:
    size_t capacity_;
    std::queue<T> queue_;
};
