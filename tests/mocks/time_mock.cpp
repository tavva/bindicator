#include "time_mock.h"

time_t mock_current_time = 0;

time_t time(time_t* t) {
    if (t != nullptr) {
        *t = mock_current_time;
    }
    return mock_current_time;
}
