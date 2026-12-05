#include "pitiq/dsa/sort.h"

#include <stddef.h>

/* a comes after b? Ties broken by id so the result is fully determined. */
static int greater(const SortItem *a, const SortItem *b, OpCounters *counters)
{
    if (counters != NULL) {
        counters->comparisons++;
    }
    if (a->key != b->key) {
        return a->key > b->key;
    }
    return a->id > b->id;
}

static void swap(SortItem *items, int32_t a, int32_t b, OpCounters *counters)
{
    SortItem temporary = items[a];
    items[a] = items[b];
    items[b] = temporary;
    if (counters != NULL) {
        counters->element_moves += 3;
    }
}

/* @lab:begin heap_sort */
static void sift_down(SortItem *items, int32_t index, int32_t size, OpCounters *counters)
{
    for (;;) {
        int32_t left = 2 * index + 1;
        int32_t right = left + 1;
        int32_t largest = index;
        if (left < size && greater(&items[left], &items[largest], counters)) {
            largest = left;
        }
        if (right < size && greater(&items[right], &items[largest], counters)) {
            largest = right;
        }
        if (largest == index) {
            return;
        }
        swap(items, index, largest, counters);
        index = largest;
    }
}

void heap_sort(SortItem *items, int32_t count, OpCounters *counters, Trace *trace)
{
    /* Phase 1: turn the array into a max-heap, bottom-up, in O(n). */
    for (int32_t i = count / 2 - 1; i >= 0; i--) {
        sift_down(items, i, count, counters);
    }
    trace_step(trace, __FILE__, __LINE__, "Array is now a max-heap: largest key at index 0", 0, -1);

    /* Phase 2: move the maximum to the end, shrink the heap, repeat. */
    for (int32_t end = count - 1; end > 0; end--) {
        swap(items, 0, end, counters);       /* largest remaining goes to its final place */
        trace_step(trace, __FILE__, __LINE__, "Swap the root (largest) into its final position", 0, end);
        sift_down(items, 0, end, counters);  /* restore the heap on items[0..end-1] */
    }
}
/* @lab:end */

/* @lab:begin bubble_sort */
void bubble_sort(SortItem *items, int32_t count, OpCounters *counters)
{
    for (int32_t pass = 0; pass < count - 1; pass++) {
        int swapped = 0;
        for (int32_t i = 0; i < count - 1 - pass; i++) {
            if (greater(&items[i], &items[i + 1], counters)) {
                swap(items, i, i + 1, counters);  /* neighbours out of order */
                swapped = 1;
            }
        }
        if (!swapped) {
            return;                          /* a pass with no swaps: already sorted */
        }
    }
}
/* @lab:end */

int sort_is_sorted(const SortItem *items, int32_t count)
{
    for (int32_t i = 1; i < count; i++) {
        if (greater(&items[i - 1], &items[i], NULL)) {
            return 0;
        }
    }
    return 1;
}
