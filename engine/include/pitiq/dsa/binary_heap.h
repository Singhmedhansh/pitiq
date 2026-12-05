/*
 * binary_heap.h — BINARY HEAP stored in an array (MIN or MAX order).
 *
 * The array is a complete binary tree:  parent(i) = (i-1)/2,
 * left(i) = 2i+1, right(i) = 2i+2. In a MIN heap every parent's key is
 * <= its children's keys, so the smallest item is at index 0. A MAX heap
 * is the mirror image.
 *
 * Keys are compared field by field: primary, then secondary, then
 * tertiary, then sequence. The race engine uses
 *   (time, event class, car id, insertion number)
 * so that two events at the same time always come out in the same order.
 *
 * Use in PitIQ:
 *   MIN order — the race event queue (through priority_queue.h).
 *   MAX order with a fixed capacity K — keeps the K fastest strategies;
 *              the slowest kept strategy is at the root (top-K selection).
 * Ownership: owns its array, which grows by doubling with realloc
 * (unless max_capacity limits it).
 */
#ifndef PITIQ_DSA_BINARY_HEAP_H
#define PITIQ_DSA_BINARY_HEAP_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum HeapOrder {
    HEAP_MIN = 0,
    HEAP_MAX = 1
} HeapOrder;

typedef struct HeapItem {
    int64_t  primary;     /* event time, or predicted race time */
    int32_t  secondary;   /* event class */
    int32_t  tertiary;    /* car id */
    uint32_t sequence;    /* insertion number: final tie-break */
    int32_t  payload;     /* index of the data this item refers to */
} HeapItem;

typedef struct BinaryHeap {
    HeapItem  *items;
    int32_t    size;
    int32_t    capacity;
    int32_t    max_capacity;   /* 0 = unlimited */
    HeapOrder  order;
    OpCounters counters;
    Trace     *trace;
} BinaryHeap;

bool binary_heap_create(BinaryHeap *heap, HeapOrder order, int32_t initial_capacity, int32_t max_capacity);
void binary_heap_destroy(BinaryHeap *heap);
bool binary_heap_insert(BinaryHeap *heap, HeapItem item);      /* O(log n); false if full / out of memory */
bool binary_heap_extract(BinaryHeap *heap, HeapItem *out);     /* O(log n); removes the root */
bool binary_heap_peek(const BinaryHeap *heap, HeapItem *out);  /* O(1) */
bool binary_heap_replace_root(BinaryHeap *heap, HeapItem item);/* O(log n); swap the root for item */
bool binary_heap_build(BinaryHeap *heap, const HeapItem *items, int32_t count); /* O(n) bottom-up */
void binary_heap_clear(BinaryHeap *heap);
bool binary_heap_check(const BinaryHeap *heap);                /* heap property holds? O(n) */
/* -1, 0 or 1: does a come before b in this heap's order? (<0 means a first) */
int  binary_heap_compare(const BinaryHeap *heap, const HeapItem *a, const HeapItem *b);
void binary_heap_to_json(const BinaryHeap *heap, JsonWriter *out);
void binary_heap_snapshot(const void *heap, JsonWriter *out);

#endif
