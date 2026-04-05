// ABOUTME: Exponential backoff configuration for error recovery
// ABOUTME: Used by WiFi reconnection and API error retry
#pragma once

#include <cstdint>
#include <algorithm>

struct RetryPolicy {
    uint32_t initialDelayMs = 30000;   // 30 seconds
    uint32_t maxDelayMs = 300000;      // 5 minutes
    float multiplier = 2.0;

    uint32_t delayForAttempt(int attempt) const {
        float delay = initialDelayMs;
        for (int i = 0; i < attempt; i++) {
            delay *= multiplier;
        }
        return std::min(static_cast<uint32_t>(delay), maxDelayMs);
    }
};
