#include "spike.h"
#include "slist.h"
#include "memory.h"
#include "pcg32.h"

static uint32_t fnv1a_update(uint32_t hash, int32_t value)
{
    uint32_t bits = (uint32_t)value;
    for (int byte = 0; byte < 4; byte++) {
        hash ^= (bits >> (8 * byte)) & 0xFFu;
        hash *= 16777619u;
    }
    return hash;
}

/* Lap time in integer milliseconds: base + quadratic tyre wear + fuel
 * + noise. All arithmetic is integer so native and WASM must agree exactly. */
static int64_t simulate_stint_ms(uint64_t seed)
{
    Pcg32 rng;
    pcg32_seed(&rng, seed, 7u);
    const int64_t base_ms        = 81000;
    const int64_t wear_linear_us = 45000;  /* 0.045 s per lap of tyre age  */
    const int64_t wear_square_us = 1000;   /* 0.001 s per lap^2            */
    int64_t total_ms = 0;
    for (int64_t lap = 0; lap < 53; lap++) {
        int64_t wear_ms = (wear_linear_us * lap + wear_square_us * lap * lap) / 1000;
        int64_t fuel_ms = (100 - (100 * lap) / 53) * 30;   /* 0.030 s per kg */
        int64_t noise_ms = (int64_t)pcg32_below(&rng, 301) - 150;
        total_ms += base_ms + wear_ms + fuel_ms + noise_ms;
    }
    return total_ms;
}

SpikeResult spike_run(const int32_t *values, int32_t count, uint64_t seed)
{
    SpikeResult result = {0};
    long allocations_before = pitiq_total_allocations();
    SList list;
    slist_init(&list);

    result.ok = 1;
    for (int32_t i = 0; i < count; i++) {
        if (!slist_append(&list, values[i])) {
            result.ok = 0;
            break;
        }
    }
    for (int32_t i = 0; i < count; i++) {
        if (values[i] % 3 == 0) {
            slist_remove_first(&list, values[i]);
        }
    }
    uint32_t hash = 2166136261u;
    for (SListNode *node = list.head; node != NULL; node = node->next) {
        result.list_sum += node->value;
        hash = fnv1a_update(hash, node->value);
    }
    result.list_size     = list.size;
    result.list_checksum = hash;
    result.allocations_total = (int32_t)(pitiq_total_allocations() - allocations_before);

    slist_destroy(&list);
    result.allocations_live_after_cleanup = (int32_t)pitiq_live_allocations();

    result.race_time_ms = simulate_stint_ms(seed);
    Pcg32 rng;
    pcg32_seed(&rng, seed, 1u);
    result.rng_first = pcg32_next(&rng);
    return result;
}
