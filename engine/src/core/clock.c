#include "pitiq/core/clock.h"

#include <time.h>

int64_t pitiq_clock_ns(void)
{
    struct timespec now;
    if (timespec_get(&now, TIME_UTC) == 0) {
        return 0;
    }
    return (int64_t)now.tv_sec * 1000000000 + (int64_t)now.tv_nsec;
}
