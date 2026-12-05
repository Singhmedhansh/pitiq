#include "pitiq/core/counters.h"

void counters_reset(OpCounters *counters)
{
    counters->comparisons = 0;
    counters->pointer_writes = 0;
    counters->element_moves = 0;
    counters->node_visits = 0;
    counters->allocations = 0;
    counters->frees = 0;
    counters->probes = 0;
    counters->rotations = 0;
}

void counters_add(OpCounters *total, const OpCounters *part)
{
    total->comparisons += part->comparisons;
    total->pointer_writes += part->pointer_writes;
    total->element_moves += part->element_moves;
    total->node_visits += part->node_visits;
    total->allocations += part->allocations;
    total->frees += part->frees;
    total->probes += part->probes;
    total->rotations += part->rotations;
}
