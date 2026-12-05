#include "pitiq/model/tyre_model.h"

static const CompoundParams PARAMS[COMPOUND_COUNT] = {
    /* pace_offset   linear   square  cliff  cliff_us */
    {    -600000,    70000,   2000,    18,    60000 },  /* soft   */
    {          0,    45000,   1000,    30,    40000 },  /* medium */
    {     450000,    30000,    600,    42,    30000 },  /* hard   */
};

const CompoundParams *compound_params(Compound compound)
{
    return &PARAMS[compound];
}

/* @lab:begin tyre_wear_us */
int64_t tyre_wear_us(Compound compound, int32_t age_laps, int32_t abrasiveness_permille)
{
    const CompoundParams *p = &PARAMS[compound];
    int64_t age = age_laps;
    int64_t wear = (p->linear_us * age + p->square_us * age * age) * abrasiveness_permille / 1000;
    if (age > p->cliff_lap) {
        int64_t beyond = age - p->cliff_lap;
        wear += p->cliff_us * beyond * beyond;   /* grip falls off a cliff */
    }
    return wear;
}
/* @lab:end */

int32_t tyre_max_stint(Compound compound)
{
    return PARAMS[compound].cliff_lap + 6;
}
