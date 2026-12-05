/*
 * pit_stop.h — PitStop abstract data type: one completed pit stop.
 */
#ifndef PITIQ_ADT_PIT_STOP_H
#define PITIQ_ADT_PIT_STOP_H

#include "pitiq/adt/tyre.h"

#include <stdint.h>

typedef enum Neutralisation {
    NEUTRAL_NONE = 0,   /* green flag */
    NEUTRAL_VSC = 1,    /* virtual safety car */
    NEUTRAL_SC = 2      /* safety car */
} Neutralisation;

typedef struct PitStop {
    int32_t        lap;              /* lap at whose end the car pitted */
    Compound       tyre_off;
    Compound       tyre_on;
    int32_t        tyre_off_age;     /* laps on the old set */
    int64_t        stationary_us;    /* time stopped in the box */
    int64_t        total_loss_us;    /* pit lane + stationary */
    Neutralisation conditions;
} PitStop;

PitStop pit_stop_make(int32_t lap, Compound off, int32_t off_age, Compound on,
                      int64_t stationary_us, int64_t total_loss_us, Neutralisation conditions);

#endif
