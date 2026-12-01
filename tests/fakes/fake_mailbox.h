// ABOUTME: Synchronous single-threaded Mailbox for testing
// ABOUTME: Uses std::deque with capacity limit; drops oldest on overflow
#pragma once

#include <deque>
#include <cstddef>
#include <cstdint>

namespace bindicator {

template <typename T>
class Mailbox {
public:
    explicit Mailbox(size_t capacity) : capacity_(capacity > 0 ? capacity : 1) {}

    void send(const T& item) {
        while (queue_.size() >= capacity_) {
            queue_.pop_front();
        }
        queue_.push_back(item);
    }

    bool receive(T& item, uint32_t /*timeoutMs*/) {
        if (queue_.empty()) {
            return false;
        }
        item = std::move(queue_.front());
        queue_.pop_front();
        return true;
    }

private:
    size_t capacity_;
    std::deque<T> queue_;
};

}  // namespace bindicator
