/*
 * lab_demos.h — deterministic demonstration scenarios for the DSA Laboratory.
 *
 * Some operations (deleting from a BST, overflowing a stack, an AVL RL
 * rotation) may not happen in a particular race. Each scenario runs the
 * real C functions on data taken from a seeded race, with a Trace attached,
 * and returns the recorded steps. The web page labels these
 * "Demonstration scenario" to keep them apart from live race traces.
 */
#ifndef PITIQ_SIM_LAB_DEMOS_H
#define PITIQ_SIM_LAB_DEMOS_H

#include "pitiq/core/json_writer.h"
#include "pitiq/sim/race_engine.h"

#include <stdbool.h>

/* Writes {"scenario": ..., "title": ..., "trace": {...}} or returns false
   for an unknown name. `race` supplies real data (it is not modified). */
bool lab_demo_run(const char *scenario, Race *race, JsonWriter *out);
void lab_demo_list(JsonWriter *out);

#endif
