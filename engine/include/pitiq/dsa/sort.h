/*
 * sort.h — HEAP SORT (and BUBBLE SORT as the slow baseline).
 *
 * Both sort an array of SortItem by key, smallest first, in place.
 *   heap_sort  : build a max-heap in the array (O(n)), then repeatedly swap
 *                the maximum to the end and sift down: O(n log n), O(1) extra.
 *   bubble_sort: swap neighbours that are out of order, pass after pass,
 *                stopping early when a pass makes no swap: O(n^2).
 *
 * Use in PitIQ: heap sort orders the grid for the start (by qualifying
 * pace) and the final classification; the Performance page compares it
 * with bubble sort on identical inputs.
 */
#ifndef PITIQ_DSA_SORT_H
#define PITIQ_DSA_SORT_H

#include "pitiq/core/counters.h"
#include "pitiq/core/trace.h"

#include <stdint.h>

typedef struct SortItem {
    int64_t key;
    int32_t id;
} SortItem;

void heap_sort(SortItem *items, int32_t count, OpCounters *counters, Trace *trace);
void bubble_sort(SortItem *items, int32_t count, OpCounters *counters);
int  sort_is_sorted(const SortItem *items, int32_t count);

#endif
