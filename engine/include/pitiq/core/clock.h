/* clock.h — monotonic time for measuring execution (never used by the simulation itself). */
#ifndef PITIQ_CORE_CLOCK_H
#define PITIQ_CORE_CLOCK_H
#include <stdint.h>
int64_t pitiq_clock_ns(void);
#endif
