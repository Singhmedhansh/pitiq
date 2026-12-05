/*
 * counters.h — operation counters kept by every data structure.
 * The DSA Laboratory and the benchmarks display these numbers, so they
 * count the steps an algorithm really performs, not estimates.
 */
#ifndef PITIQ_CORE_COUNTERS_H
#define PITIQ_CORE_COUNTERS_H

#include <stdint.h>

typedef struct OpCounters {
    int64_t comparisons;     /* key or value comparisons */
    int64_t pointer_writes;  /* assignments to next/prev/child/... pointers */
    int64_t element_moves;   /* array element copies or swaps */
    int64_t node_visits;     /* nodes or slots read while searching/traversing */
    int64_t allocations;     /* successful allocations made by the structure */
    int64_t frees;           /* blocks released by the structure */
    int64_t probes;          /* hash table slots inspected */
    int64_t rotations;       /* AVL rotations */
} OpCounters;

void counters_reset(OpCounters *counters);
void counters_add(OpCounters *total, const OpCounters *part);

#endif
