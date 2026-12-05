/*
 * circular_queue.h — CIRCULAR QUEUE in a fixed array.
 *
 * The array is treated as a ring: after the last slot comes slot 0 again,
 * using   index = (front + count) % capacity.   Every slot can be reused, so
 * there is no "false full" problem.
 *
 * Use in PitIQ: each driver's rolling telemetry — the last N sector times.
 * In OVERWRITE mode a full queue drops its oldest item to make room, which
 * is exactly what a rolling buffer needs. In REJECT mode a full queue
 * refuses the new item (the textbook behaviour, used in the benchmark).
 * Ownership: owns its array.
 */
#ifndef PITIQ_DSA_CIRCULAR_QUEUE_H
#define PITIQ_DSA_CIRCULAR_QUEUE_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"
#include "pitiq/dsa/items.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum CircularQueueMode {
    CQ_REJECT_WHEN_FULL = 0,
    CQ_OVERWRITE_OLDEST = 1
} CircularQueueMode;

typedef struct CircularQueue {
    QueueItem        *items;
    int32_t           capacity;
    int32_t           front;      /* index of the oldest item */
    int32_t           count;      /* number of items stored */
    CircularQueueMode mode;
    int32_t           overwritten;
    OpCounters        counters;
    Trace            *trace;
} CircularQueue;

bool circular_queue_create(CircularQueue *queue, int32_t capacity, CircularQueueMode mode);
void circular_queue_destroy(CircularQueue *queue);
bool circular_queue_enqueue(CircularQueue *queue, QueueItem item);  /* O(1) */
bool circular_queue_dequeue(CircularQueue *queue, QueueItem *out);  /* O(1); false if empty */
bool circular_queue_get(const CircularQueue *queue, int32_t position, QueueItem *out); /* 0 = oldest */
bool circular_queue_is_empty(const CircularQueue *queue);
bool circular_queue_is_full(const CircularQueue *queue);
void circular_queue_clear(CircularQueue *queue);
void circular_queue_to_json(const CircularQueue *queue, JsonWriter *out);
void circular_queue_snapshot(const void *queue, JsonWriter *out);

#endif
