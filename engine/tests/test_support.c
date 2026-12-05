#include "test_support.h"
#include "pitiq/core/memory.h"
#include "unity.h"

static int64_t live_at_start = 0;

void leak_check_begin(void)
{
    pitiq_fail_allocation_after(-1);
    live_at_start = pitiq_live_allocations();
}

void leak_check_end(void)
{
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(live_at_start, pitiq_live_allocations(), "memory leak: live allocation count changed");
}

PitStop test_stop(int32_t lap)
{
    return pit_stop_make(lap, COMPOUND_MEDIUM, lap, COMPOUND_HARD, 2400000, 22500000, NEUTRAL_NONE);
}

uint32_t test_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}
