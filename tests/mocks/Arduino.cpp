#include "Arduino.h"

SerialClass Serial;

static unsigned long mock_millis = 0;

unsigned long millis() {
    return mock_millis;
}
