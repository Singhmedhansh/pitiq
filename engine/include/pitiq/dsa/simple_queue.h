/*
 * simple_queue.h — SIMPLE (LINEAR) QUEUE in an array.
 *
 *   items: [ x | x | a | b | c |   ]
 *                    ^front    ^rear
 *
 * Enqueue writes at rear+1, dequeue reads at front. Slots before `front`
 * are never reused, so the queue can report "full" while most of the array
 * is empty — the classic "false full" problem that the circular queue fixes.
 * When the queue becomes empty, front and rear are reset to the start.
 *
 * Use in PitIQ: the engine's outbox of updates for the UI/CLI, breadth-first
 * search, level-order tree traversal, and the linear-vs-circular benchmark.
 * Ownership: owns its array.
 */
#ifndef PITIQ_DSA_SIMPLE_QUEUE_H
#define PITIQ_DSA_SIMPLE_QUEUE_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"
#include "pitiq/dsa/items.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct SimpleQueue {
    QueueItem *items;
    int32_t    capacity;
    int32_t    front;        /* index of the first item */
    int32_t    rear;         /* index of the last item, -1 if never used */
    int32_t    false_full_events; /* enqueues refused while slots were free */
    OpCounters counters;
    Trace     *trace;
} SimpleQueue;

bool simple_queue_create(SimpleQueue *queue, int32_t capacity);
void simple_queue_destroy(SimpleQueue *queue);
bool simple_queue_enqueue(SimpleQueue *queue, QueueItem item);   /* O(1); false if rear is at the end */
bool simple_queue_dequeue(SimpleQueue *queue, QueueItem *out);   /* O(1); false if empty */
bool simple_queue_peek(const SimpleQueue *queue, QueueItem *out);
bool simple_queue_is_empty(const SimpleQueue *queue);
int32_t simple_queue_size(const SimpleQueue *queue);
void simple_queue_clear(SimpleQueue *queue);
void simple_queue_to_json(const SimpleQueue *queue, JsonWriter *out);
void simple_queue_snapshot(const void *queue, JsonWriter *out);

#endif
