// ABOUTME: Typed, thread-safe, single-producer/single-consumer channel
// ABOUTME: Selects platform-specific implementation via build defines
#pragma once

#if defined(TESTING)
    #include "fakes/fake_mailbox.h"
#elif defined(ESP32_PLATFORM)
    #include "platform_esp32/esp32_mailbox.h"
#else
    #include "simulator/platform_simulator/sim_mailbox.h"
#endif
