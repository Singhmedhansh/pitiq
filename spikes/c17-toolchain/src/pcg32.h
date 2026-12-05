/* pcg32.h — PCG32 random number generator (integer only, portable). */
#ifndef PITIQ_PCG32_H
#define PITIQ_PCG32_H
#include <stdint.h>
typedef struct { uint64_t state; uint64_t increment; } Pcg32;
void     pcg32_seed(Pcg32 *rng, uint64_t seed, uint64_t stream);
uint32_t pcg32_next(Pcg32 *rng);
uint32_t pcg32_below(Pcg32 *rng, uint32_t bound);   /* unbiased 0..bound-1 */
#endif
