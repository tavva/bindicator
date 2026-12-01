// ABOUTME: Typed, thread-safe, single-producer/single-consumer channel
// ABOUTME: Selects platform-specific implementation via build defines
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_MAILBOX_H
#define BINDICATOR_SRC_PLATFORM_MAILBOX_H

#if defined(TESTING)
    #include "fakes/fake_mailbox.h"
#elif defined(ARDUINO_ARCH_ESP32) || defined(ESP32) || defined(ESP32_PLATFORM)
    #include "src/platform_esp32/esp32_mailbox.h"
#else
    #include "simulator/platform_simulator/sim_mailbox.h"
#endif

#endif  // BINDICATOR_SRC_PLATFORM_MAILBOX_H
