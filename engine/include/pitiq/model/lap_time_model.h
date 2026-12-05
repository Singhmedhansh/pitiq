/*
 * lap_time_model.h — integer lap-time model (SIMULATION_MODEL.md section 1).
 *
 *   lap = base + compound offset + tyre wear + fuel effect + driver offset + weather
 *
 * The strategy engine uses exactly this deterministic part to predict race
 * times; the race engine adds noise, traffic and neutralisations on top.
 */
#ifndef PITIQ_MODEL_LAP_TIME_MODEL_H
#define PITIQ_MODEL_LAP_TIME_MODEL_H

#include "pitiq/adt/tyre.h"
#include "pitiq/core/pcg32.h"
#include "pitiq/model/weather_model.h"

#include <stdint.h>

#define FUEL_START_G 100000           /* 100 kg */
#define FUEL_US_PER_KG 30000          /* 0.030 s per kg (rule of thumb) */
#define STATIONARY_BASE_US 2400000    /* 2.4 s */
#define STATIONARY_MAX_US 8000000
#define EXPECTED_STATIONARY_US 2800000

typedef struct LapModel {
    int64_t base_lap_us;              /* new mediums, empty tank */
    int32_t abrasiveness_permille;
    int32_t race_laps;
    int64_t pit_lane_us;              /* green-flag pit lane loss */
} LapModel;

/* Fuel on board at the start of `lap` (1-based), in grams. */
int32_t fuel_at_lap_g(const LapModel *model, int32_t lap);

/* Deterministic lap time: tyre age is laps already done on this set. */
int64_t lap_time_us(const LapModel *model, Compound compound, int32_t tyre_age, int32_t lap,
                    int64_t driver_offset_us, Weather weather);

/* Approximately normal noise with standard deviation `sigma_us`, using the
   Irwin-Hall sum of 12 uniform integers. Clamped to +-3 sigma. */
int64_t gaussian_noise_us(Pcg32 *rng, int64_t sigma_us);

/* Stationary time for one stop: 2.4 s + an exponential draw, capped. */
int64_t stationary_time_us(Pcg32 *rng);

/* Integer division rounded half-to-even (one rule used everywhere). */
int64_t div_round(int64_t numerator, int64_t denominator);

#endif
