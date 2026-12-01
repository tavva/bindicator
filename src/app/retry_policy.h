// ABOUTME: Exponential backoff configuration for error recovery
// ABOUTME: Used by WiFi reconnection and API error retry
#pragma once
#ifndef BINDICATOR_SRC_APP_RETRY_POLICY_H
#define BINDICATOR_SRC_APP_RETRY_POLICY_H

#include <cstdint>
#include <algorithm>

namespace bindicator {

struct RetryPolicy {
    uint32_t initialDelayMs = 30000;   // 30 seconds
    uint32_t maxDelayMs = 300000;      // 5 minutes
    float multiplier = 2.0f;

    uint32_t delayForAttempt(int attempt) const {
        float delay = static_cast<float>(initialDelayMs);
        for (int i = 0; i < attempt; i++) {
            delay *= multiplier;
            if (delay >= static_cast<float>(maxDelayMs)) {
                return maxDelayMs;
            }
        }
        return std::min(static_cast<uint32_t>(delay), maxDelayMs);
    }
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_RETRY_POLICY_H
