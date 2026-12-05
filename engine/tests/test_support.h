/* test_support.h — helpers shared by all PitIQ Unity tests. */
#ifndef PITIQ_TEST_SUPPORT_H
#define PITIQ_TEST_SUPPORT_H
#include <stdint.h>
#include "pitiq/adt/pit_stop.h"

/* Remembers the live allocation count at setUp and checks it at tearDown. */
void    leak_check_begin(void);
void    leak_check_end(void);
PitStop test_stop(int32_t lap);
/* Small deterministic generator for random operation tests. */
uint32_t test_random(uint32_t *state);
#endif
