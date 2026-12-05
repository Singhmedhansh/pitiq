/*
 * priority_queue.h — PRIORITY QUEUE of race events, built on a MIN binary heap.
 *
 * Every event is inserted with (time, event class, car id). The queue adds
 * a fourth key, an insertion sequence number, so that events that tie on
 * all three still leave the queue in a fixed order. The earliest event is
 * always removed first.
 *
 * Ownership: owns its heap. The payload is an index into the race's event
 * pool; the priority queue does not own the pool.
 */
#ifndef PITIQ_DSA_PRIORITY_QUEUE_H
#define PITIQ_DSA_PRIORITY_QUEUE_H

#include "pitiq/dsa/binary_heap.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct PriorityQueue {
    BinaryHeap heap;
    uint32_t   next_sequence;
} PriorityQueue;

bool priority_queue_create(PriorityQueue *queue, int32_t initial_capacity);
void priority_queue_destroy(PriorityQueue *queue);
bool priority_queue_push(PriorityQueue *queue, int64_t time_us, int32_t event_class,
                         int32_t car_id, int32_t payload);             /* O(log n) */
bool priority_queue_pop(PriorityQueue *queue, HeapItem *out);         /* O(log n): earliest event */
bool priority_queue_peek(const PriorityQueue *queue, HeapItem *out);  /* O(1) */
int32_t priority_queue_size(const PriorityQueue *queue);
void priority_queue_clear(PriorityQueue *queue);

#endif
