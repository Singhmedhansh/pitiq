/*
 * weather_model.h — three-state weather Markov chain (SIMULATION_MODEL.md section 6).
 */
#ifndef PITIQ_MODEL_WEATHER_MODEL_H
#define PITIQ_MODEL_WEATHER_MODEL_H

#include "pitiq/adt/tyre.h"
#include "pitiq/core/pcg32.h"

#include <stdint.h>

typedef enum Weather {
    WEATHER_DRY = 0,
    WEATHER_DAMP = 1,
    WEATHER_WET = 2,
    WEATHER_COUNT = 3
} Weather;

Weather     weather_next(Weather now, Pcg32 *rng);           /* one lap of the Markov chain */
int64_t     weather_penalty_us(Weather weather, Compound compound);
int32_t     weather_incident_multiplier(Weather weather);    /* 1 or 3 */
const char *weather_name(Weather weather);

#endif
