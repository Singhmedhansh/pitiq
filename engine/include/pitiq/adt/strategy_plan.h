/*
 * strategy_plan.h — StrategyPlan abstract data type: a race split into stints.
 *
 * Stint i runs from the lap after the previous stint's end_lap up to and
 * including its own end_lap, on one compound. The car pits at the end of
 * every stint except the last.
 *
 *   start (lap 0) | M until lap 22 | H until lap 53 (finish)
 *   -> one stop, at the end of lap 22
 */
#ifndef PITIQ_ADT_STRATEGY_PLAN_H
#define PITIQ_ADT_STRATEGY_PLAN_H

#include "pitiq/adt/tyre.h"

#include <stdbool.h>
#include <stdint.h>

#define MAX_STINTS 5     /* up to 4 stops */

typedef struct Stint {
    Compound compound;
    int32_t  end_lap;
} Stint;

typedef struct StrategyPlan {
    int32_t start_lap;          /* laps already completed when the plan starts */
    int32_t start_tyre_age;     /* age of the tyres fitted at start_lap */
    int32_t stint_count;
    Stint   stints[MAX_STINTS];
} StrategyPlan;

StrategyPlan strategy_plan_empty(int32_t start_lap, int32_t start_tyre_age);
bool    strategy_plan_add_stint(StrategyPlan *plan, Compound compound, int32_t end_lap);
int32_t strategy_plan_stop_count(const StrategyPlan *plan);
bool    strategy_plan_equal(const StrategyPlan *a, const StrategyPlan *b);
/* Writes text such as "M-22 H-53" (needs at least 48 bytes). */
void    strategy_plan_describe(const StrategyPlan *plan, char *out, int32_t out_size);

#endif
