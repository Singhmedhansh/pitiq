#include "pitiq/adt/strategy_plan.h"

#include <stdio.h>

StrategyPlan strategy_plan_empty(int32_t start_lap, int32_t start_tyre_age)
{
    StrategyPlan plan;
    plan.start_lap = start_lap;
    plan.start_tyre_age = start_tyre_age;
    plan.stint_count = 0;
    for (int32_t i = 0; i < MAX_STINTS; i++) {
        plan.stints[i].compound = COMPOUND_MEDIUM;
        plan.stints[i].end_lap = 0;
    }
    return plan;
}

bool strategy_plan_add_stint(StrategyPlan *plan, Compound compound, int32_t end_lap)
{
    if (plan->stint_count >= MAX_STINTS) {
        return false;
    }
    plan->stints[plan->stint_count].compound = compound;
    plan->stints[plan->stint_count].end_lap = end_lap;
    plan->stint_count++;
    return true;
}

int32_t strategy_plan_stop_count(const StrategyPlan *plan)
{
    return plan->stint_count > 0 ? plan->stint_count - 1 : 0;
}

bool strategy_plan_equal(const StrategyPlan *a, const StrategyPlan *b)
{
    if (a->start_lap != b->start_lap || a->stint_count != b->stint_count) {
        return false;
    }
    for (int32_t i = 0; i < a->stint_count; i++) {
        if (a->stints[i].compound != b->stints[i].compound || a->stints[i].end_lap != b->stints[i].end_lap) {
            return false;
        }
    }
    return true;
}

void strategy_plan_describe(const StrategyPlan *plan, char *out, int32_t out_size)
{
    int32_t used = 0;
    out[0] = '\0';
    for (int32_t i = 0; i < plan->stint_count && used < out_size; i++) {
        int written = snprintf(out + used, (size_t)(out_size - used), "%s%c-%d",
                               i == 0 ? "" : " ", compound_letter(plan->stints[i].compound),
                               (int)plan->stints[i].end_lap);
        if (written < 0) {
            break;
        }
        used += written;
    }
}
