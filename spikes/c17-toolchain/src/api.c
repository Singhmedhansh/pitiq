/* api.c — C ABI exported to JavaScript. Only built for WebAssembly.
 * JavaScript writes input into memory obtained from api_alloc(), calls
 * api_run(), then reads the SpikeResult struct straight out of memory. */
#include "api.h"
#include <stdlib.h>

#define EXPORT(name) __attribute__((export_name(name)))

static SpikeResult last_result;

EXPORT("api_alloc") void *api_alloc(int32_t bytes) { return malloc((size_t)bytes); }
EXPORT("api_free")  void  api_free(void *pointer)  { free(pointer); }

EXPORT("api_run")
const SpikeResult *api_run(const int32_t *values, int32_t count, uint32_t seed_low, uint32_t seed_high)
{
    uint64_t seed = ((uint64_t)seed_high << 32) | seed_low;
    last_result = spike_run(values, count, seed);
    return &last_result;
}

EXPORT("api_result_size") int32_t api_result_size(void) { return (int32_t)sizeof(SpikeResult); }

/* The JavaScript reader depends on this exact layout. */
#include <stddef.h>
_Static_assert(offsetof(SpikeResult, list_size) == 0,  "layout");
_Static_assert(offsetof(SpikeResult, list_sum) == 8,   "layout");
_Static_assert(offsetof(SpikeResult, list_checksum) == 16, "layout");
_Static_assert(offsetof(SpikeResult, race_time_ms) == 24,  "layout");
_Static_assert(offsetof(SpikeResult, rng_first) == 32, "layout");
_Static_assert(offsetof(SpikeResult, allocations_total) == 36, "layout");
_Static_assert(offsetof(SpikeResult, allocations_live_after_cleanup) == 40, "layout");
_Static_assert(offsetof(SpikeResult, ok) == 44, "layout");
_Static_assert(sizeof(SpikeResult) == 48, "layout");
