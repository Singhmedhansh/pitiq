/*
 * pcg32.h — PCG32 random number generator (M. E. O'Neill, pcg-random.org).
 * Uses only integer arithmetic, so the same seed gives the same numbers on
 * every compiler and in WebAssembly.
 */
#ifndef PITIQ_CORE_PCG32_H
#define PITIQ_CORE_PCG32_H

#include <stdint.h>

typedef struct Pcg32 {
    uint64_t state;
    uint64_t increment; /* must be odd; selects one of 2^63 streams */
} Pcg32;

void     pcg32_seed(Pcg32 *rng, uint64_t seed, uint64_t stream);
uint32_t pcg32_next(Pcg32 *rng);
uint32_t pcg32_below(Pcg32 *rng, uint32_t bound);               /* uniform in [0, bound) */
int64_t  pcg32_range(Pcg32 *rng, int64_t low, int64_t high);    /* uniform in [low, high] */
int      pcg32_chance(Pcg32 *rng, uint32_t probability_per_10000); /* 1 with that probability */
uint64_t splitmix64(uint64_t value);  /* turns a user seed into well-mixed bits */

#endif
