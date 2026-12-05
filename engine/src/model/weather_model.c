#include "pitiq/model/weather_model.h"

/* Probability of moving from row state to column state, per 10000. */
static const uint32_t TRANSITION[WEATHER_COUNT][WEATHER_COUNT] = {
    /* to:  dry   damp   wet */
    {     9700,   300,     0 },   /* from dry  */
    {     1000,  8200,   800 },   /* from damp */
    {        0,  1500,  8500 },   /* from wet  */
};

Weather weather_next(Weather now, Pcg32 *rng)
{
    uint32_t draw = pcg32_below(rng, 10000u);
    uint32_t cumulative = 0;
    for (int32_t next = 0; next < WEATHER_COUNT; next++) {
        cumulative += TRANSITION[now][next];
        if (draw < cumulative) {
            return (Weather)next;
        }
    }
    return now;
}

int64_t weather_penalty_us(Weather weather, Compound compound)
{
    switch (weather) {
    case WEATHER_DAMP: return compound == COMPOUND_SOFT ? 2500000 : 3000000;
    case WEATHER_WET:  return 9000000;
    default:           return 0;
    }
}

int32_t weather_incident_multiplier(Weather weather)
{
    return weather == WEATHER_WET ? 3 : 1;
}

const char *weather_name(Weather weather)
{
    switch (weather) {
    case WEATHER_DRY:  return "dry";
    case WEATHER_DAMP: return "damp";
    case WEATHER_WET:  return "wet";
    default:           return "unknown";
    }
}
