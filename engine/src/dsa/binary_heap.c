#include "pitiq/dsa/binary_heap.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

/* Compares two keys field by field. Returns <0 if a < b, 0 if equal, >0 if a > b. */
static int compare_keys(const HeapItem *a, const HeapItem *b)
{
    if (a->primary != b->primary) {
        return a->primary < b->primary ? -1 : 1;
    }
    if (a->secondary != b->secondary) {
        return a->secondary < b->secondary ? -1 : 1;
    }
    if (a->tertiary != b->tertiary) {
        return a->tertiary < b->tertiary ? -1 : 1;
    }
    if (a->sequence != b->sequence) {
        return a->sequence < b->sequence ? -1 : 1;
    }
    return 0;
}

int binary_heap_compare(const BinaryHeap *heap, const HeapItem *a, const HeapItem *b)
{
    int result = compare_keys(a, b);
    return heap->order == HEAP_MIN ? result : -result;
}

/* True if the item at index a should be above the item at index b. */
static bool comes_first(BinaryHeap *heap, int32_t a, int32_t b)
{
    heap->counters.comparisons++;
    return binary_heap_compare(heap, &heap->items[a], &heap->items[b]) < 0;
}

static void swap_items(BinaryHeap *heap, int32_t a, int32_t b)
{
    HeapItem temporary = heap->items[a];
    heap->items[a] = heap->items[b];
    heap->items[b] = temporary;
    heap->counters.element_moves += 3;
}

bool binary_heap_create(BinaryHeap *heap, HeapOrder order, int32_t initial_capacity, int32_t max_capacity)
{
    heap->items = NULL;
    heap->size = 0;
    heap->capacity = 0;
    heap->max_capacity = max_capacity;
    heap->order = order;
    counters_reset(&heap->counters);
    heap->trace = NULL;
    if (initial_capacity <= 0) {
        initial_capacity = 16;
    }
    if (max_capacity > 0 && initial_capacity > max_capacity) {
        initial_capacity = max_capacity;
    }
    heap->items = pitiq_malloc(sizeof(HeapItem) * (size_t)initial_capacity);
    if (heap->items == NULL) {
        return false;
    }
    heap->capacity = initial_capacity;
    heap->counters.allocations++;
    return true;
}

void binary_heap_destroy(BinaryHeap *heap)
{
    if (heap->items != NULL) {
        heap->counters.frees++;
    }
    pitiq_free(heap->items);
    heap->items = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

void binary_heap_clear(BinaryHeap *heap)
{
    heap->size = 0;
}

/* Doubles the array. Returns false if the heap may not or cannot grow. */
static bool grow(BinaryHeap *heap)
{
    if (heap->max_capacity > 0 && heap->capacity >= heap->max_capacity) {
        return false;
    }
    if (heap->capacity > INT32_MAX / 2) {
        return false;
    }
    /* A heap that was destroyed or never created has capacity 0: start at 16
       (0 * 2 would stay 0 and the next write would overflow). */
    int32_t new_capacity = heap->capacity > 0 ? heap->capacity * 2 : 16;
    if (heap->max_capacity > 0 && new_capacity > heap->max_capacity) {
        new_capacity = heap->max_capacity;
    }
    HeapItem *bigger = pitiq_realloc(heap->items, sizeof(HeapItem) * (size_t)new_capacity);
    if (bigger == NULL) {
        return false;                        /* old array still valid */
    }
    heap->items = bigger;
    heap->capacity = new_capacity;
    return true;
}

/* @lab:begin binary_heap_sift_up */
static void sift_up(BinaryHeap *heap, int32_t index)
{
    while (index > 0) {
        int32_t parent = (index - 1) / 2;
        trace_step(heap->trace, __FILE__, __LINE__, "Compare the item with its parent", index, parent);
        if (!comes_first(heap, index, parent)) {
            break;                           /* parent already comes first: done */
        }
        swap_items(heap, index, parent);     /* child moves up one level */
        trace_step(heap->trace, __FILE__, __LINE__, "Child comes first: swap with parent", parent, index);
        index = parent;
    }
}
/* @lab:end */

/* @lab:begin binary_heap_sift_down */
static void sift_down(BinaryHeap *heap, int32_t index)
{
    for (;;) {
        int32_t left = 2 * index + 1;
        int32_t right = 2 * index + 2;
        int32_t best = index;
        if (left < heap->size && comes_first(heap, left, best)) {
            best = left;
        }
        if (right < heap->size && comes_first(heap, right, best)) {
            best = right;
        }
        trace_step(heap->trace, __FILE__, __LINE__, "Find which of parent, left and right comes first", index, best);
        if (best == index) {
            break;                           /* heap property restored */
        }
        swap_items(heap, index, best);       /* move the parent down */
        trace_step(heap->trace, __FILE__, __LINE__, "Swap the parent with that child", best, index);
        index = best;
    }
}
/* @lab:end */

/* @lab:begin binary_heap_insert */
bool binary_heap_insert(BinaryHeap *heap, HeapItem item)
{
    if (heap->size == heap->capacity && !grow(heap)) {
        return false;
    }
    heap->items[heap->size] = item;          /* place at the first free leaf */
    heap->counters.element_moves++;
    heap->size++;
    trace_step(heap->trace, __FILE__, __LINE__, "Place the new item at the end of the array", heap->size - 1, -1);
    sift_up(heap, heap->size - 1);           /* then let it rise */
    return true;
}
/* @lab:end */

/* @lab:begin binary_heap_extract */
bool binary_heap_extract(BinaryHeap *heap, HeapItem *out)
{
    if (heap->size == 0) {
        return false;
    }
    *out = heap->items[0];                   /* the root comes first */
    trace_step(heap->trace, __FILE__, __LINE__, "Take the root: it comes first", 0, -1);
    heap->size--;
    if (heap->size > 0) {
        heap->items[0] = heap->items[heap->size]; /* last leaf becomes the root */
        heap->counters.element_moves++;
        trace_step(heap->trace, __FILE__, __LINE__, "Move the last leaf to the root", 0, -1);
        sift_down(heap, 0);                  /* and let it sink */
    }
    return true;
}
/* @lab:end */

bool binary_heap_peek(const BinaryHeap *heap, HeapItem *out)
{
    if (heap->size == 0) {
        return false;
    }
    *out = heap->items[0];
    return true;
}

bool binary_heap_replace_root(BinaryHeap *heap, HeapItem item)
{
    if (heap->size == 0) {
        return false;
    }
    heap->items[0] = item;
    heap->counters.element_moves++;
    trace_step(heap->trace, __FILE__, __LINE__, "Replace the root with the new item", 0, -1);
    sift_down(heap, 0);
    return true;
}

/* @lab:begin binary_heap_build */
bool binary_heap_build(BinaryHeap *heap, const HeapItem *items, int32_t count)
{
    if (count < 0 || (count > 0 && items == NULL)) {
        return false;
    }
    while (heap->capacity < count) {
        if (!grow(heap)) {
            return false;
        }
    }
    for (int32_t i = 0; i < count; i++) {
        heap->items[i] = items[i];
        heap->counters.element_moves++;
    }
    heap->size = count;
    /* Sift down every internal node, from the last one up to the root. */
    for (int32_t i = count / 2 - 1; i >= 0; i--) {
        sift_down(heap, i);
    }
    return true;
}
/* @lab:end */

bool binary_heap_check(const BinaryHeap *heap)
{
    for (int32_t i = 1; i < heap->size; i++) {
        int32_t parent = (i - 1) / 2;
        if (binary_heap_compare(heap, &heap->items[i], &heap->items[parent]) < 0) {
            return false;                    /* a child comes before its parent */
        }
    }
    return true;
}

void binary_heap_to_json(const BinaryHeap *heap, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "binary_heap");
    json_key_string(out, "order", heap->order == HEAP_MIN ? "min" : "max");
    json_key_int(out, "size", heap->size);
    json_key_int(out, "capacity", heap->capacity);
    json_key(out, "items");
    json_begin_array(out);
    for (int32_t i = 0; i < heap->size; i++) {
        json_begin_object(out);
        json_key_int(out, "index", i);
        json_key_int(out, "primary", heap->items[i].primary);
        json_key_int(out, "secondary", heap->items[i].secondary);
        json_key_int(out, "tertiary", heap->items[i].tertiary);
        json_key_int(out, "sequence", heap->items[i].sequence);
        json_key_int(out, "payload", heap->items[i].payload);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void binary_heap_snapshot(const void *heap, JsonWriter *out)
{
    binary_heap_to_json((const BinaryHeap *)heap, out);
}
