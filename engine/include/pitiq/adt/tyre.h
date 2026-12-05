/*
 * tyre.h — Tyre abstract data type.
 * A tyre set has a compound (soft, medium or hard) and an age in laps.
 */
#ifndef PITIQ_ADT_TYRE_H
#define PITIQ_ADT_TYRE_H

#include <stdint.h>

typedef enum Compound {
    COMPOUND_SOFT = 0,
    COMPOUND_MEDIUM = 1,
    COMPOUND_HARD = 2,
    COMPOUND_COUNT = 3
} Compound;

typedef struct Tyre {
    Compound compound;
    int32_t  age_laps;   /* laps completed on this set */
} Tyre;

Tyre        tyre_new(Compound compound);           /* fresh set, age 0 */
void        tyre_complete_lap(Tyre *tyre);         /* age += 1 */
char        compound_letter(Compound compound);    /* 'S', 'M', 'H' */
const char *compound_name(Compound compound);      /* "soft", ... */

#endif
