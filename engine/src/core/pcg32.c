#include "pitiq/core/pcg32.h"

uint32_t pcg32_next(Pcg32 *rng)
{
    uint64_t old_state = rng->state;
    rng->state = old_state * 6364136223846793005ULL + rng->increment;
    uint32_t xorshifted = (uint32_t)(((old_state >> 18u) ^ old_state) >> 27u);
    uint32_t rotation = (uint32_t)(old_state >> 59u);
    return (xorshifted >> rotation) | (xorshifted << ((0u - rotation) & 31u));
}

void pcg32_seed(Pcg32 *rng, uint64_t seed, uint64_t stream)
{
    rng->state = 0u;
    rng->increment = (stream << 1u) | 1u;
    pcg32_next(rng);
    rng->state += seed;
    pcg32_next(rng);
}

uint32_t pcg32_below(Pcg32 *rng, uint32_t bound)
{
    if (bound <= 1u) {
        return 0u;
    }
    /* Reject the few values that would make some results more likely. */
    uint32_t threshold = (0u - bound) % bound;
    for (;;) {
        uint32_t value = pcg32_next(rng);
        if (value >= threshold) {
            return value % bound;
        }
    }
}

int64_t pcg32_range(Pcg32 *rng, int64_t low, int64_t high)
{
    if (high <= low) {
        return low;
    }
    uint64_t span = (uint64_t)(high - low) + 1u;
    if (span > 0xFFFFFFFFu) {
        uint64_t value = ((uint64_t)pcg32_next(rng) << 32) | pcg32_next(rng);
        return low + (int64_t)(value % span);
    }
    return low + (int64_t)pcg32_below(rng, (uint32_t)span);
}

int pcg32_chance(Pcg32 *rng, uint32_t probability_per_10000)
{
    return pcg32_below(rng, 10000u) < probability_per_10000;
}

uint64_t splitmix64(uint64_t value)
{
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}
