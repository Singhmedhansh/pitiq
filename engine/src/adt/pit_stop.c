#include "pitiq/adt/pit_stop.h"

PitStop pit_stop_make(int32_t lap, Compound off, int32_t off_age, Compound on,
                      int64_t stationary_us, int64_t total_loss_us, Neutralisation conditions)
{
    PitStop stop;
    stop.lap = lap;
    stop.tyre_off = off;
    stop.tyre_off_age = off_age;
    stop.tyre_on = on;
    stop.stationary_us = stationary_us;
    stop.total_loss_us = total_loss_us;
    stop.conditions = conditions;
    return stop;
}
