/* spike.h — the computation run identically by the native CLI and by WASM. */
#ifndef PITIQ_SPIKE_H
#define PITIQ_SPIKE_H
#include <stdint.h>

typedef struct {
    int32_t  list_size;
    int64_t  list_sum;
    uint32_t list_checksum;      /* FNV-1a over the final list contents */
    int64_t  race_time_ms;       /* integer fixed-point lap-time model */
    uint32_t rng_first;          /* first PCG32 output for the seed */
    int32_t  allocations_total;
    int32_t  allocations_live_after_cleanup;
    int32_t  ok;                 /* 0 = out of memory */
} SpikeResult;

/* Builds a linked list from `values`, removes every value divisible by 3,
 * runs a 53-lap integer lap-time model, then frees everything. */
SpikeResult spike_run(const int32_t *values, int32_t count, uint64_t seed);
#endif
