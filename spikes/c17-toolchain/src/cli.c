/* cli.c — native program: generates the same input as the JS harness,
 * runs spike_run() and prints JSON. No Node, browser or network needed. */
#include "spike.h"
#include "pcg32.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const int32_t count = 1000;
    const uint64_t seed = 2026u;
    int32_t *values = malloc(sizeof *values * (size_t)count);
    if (values == NULL) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    Pcg32 rng;
    pcg32_seed(&rng, seed, 99u);
    for (int32_t i = 0; i < count; i++) {
        values[i] = (int32_t)pcg32_below(&rng, 100000);
    }
    SpikeResult r = spike_run(values, count, seed);
    printf("{\"list_size\":%" PRId32 ",\"list_sum\":%" PRId64 ",\"list_checksum\":%" PRIu32
           ",\"race_time_ms\":%" PRId64 ",\"rng_first\":%" PRIu32 ",\"allocations_total\":%" PRId32
           ",\"allocations_live_after_cleanup\":%" PRId32 ",\"ok\":%" PRId32 "}\n",
           r.list_size, r.list_sum, r.list_checksum, r.race_time_ms, r.rng_first,
           r.allocations_total, r.allocations_live_after_cleanup, r.ok);
    free(values);
    return 0;
}
