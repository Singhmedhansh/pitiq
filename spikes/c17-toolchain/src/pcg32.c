#include "pcg32.h"

uint32_t pcg32_next(Pcg32 *rng)
{
    uint64_t old_state = rng->state;
    rng->state = old_state * 6364136223846793005ULL + rng->increment;
    uint32_t xorshifted = (uint32_t)(((old_state >> 18u) ^ old_state) >> 27u);
    uint32_t rotation   = (uint32_t)(old_state >> 59u);
    return (xorshifted >> rotation) | (xorshifted << ((-rotation) & 31u));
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
    uint32_t threshold = (uint32_t)(-bound) % bound;
    for (;;) {
        uint32_t r = pcg32_next(rng);
        if (r >= threshold) {
            return r % bound;
        }
    }
}
