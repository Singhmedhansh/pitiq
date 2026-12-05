/*
 * tyre_model.h — integer tyre model (see SIMULATION_MODEL.md section 2).
 *
 *   wear(age) = linear * age + square * age^2                      age <= cliff
 *             = linear * age + square * age^2 + cliff_rate * (age - cliff)^2  after
 *
 * All values are simulation assumptions, in microseconds.
 */
#ifndef PITIQ_MODEL_TYRE_MODEL_H
#define PITIQ_MODEL_TYRE_MODEL_H

#include "pitiq/adt/tyre.h"

#include <stdint.h>

typedef struct CompoundParams {
    int64_t pace_offset_us;   /* fresh-tyre pace relative to the medium */
    int64_t linear_us;        /* per lap of age */
    int64_t square_us;        /* per lap^2 of age */
    int32_t cliff_lap;        /* age after which grip falls away quickly */
    int64_t cliff_us;         /* per lap^2 beyond the cliff */
} CompoundParams;

const CompoundParams *compound_params(Compound compound);

/* Extra lap time caused by tyre wear at this age, scaled by the circuit's
   abrasiveness (1000 = normal). O(1). */
int64_t tyre_wear_us(Compound compound, int32_t age_laps, int32_t abrasiveness_permille);

/* Longest sensible stint on a compound: cliff + 6 laps. */
int32_t tyre_max_stint(Compound compound);

#endif
