#include "pitiq/dsa/circular_queue.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

bool circular_queue_create(CircularQueue *queue, int32_t capacity, CircularQueueMode mode)
{
    queue->items = NULL;
    queue->capacity = 0;
    queue->front = 0;
    queue->count = 0;
    queue->mode = mode;
    queue->overwritten = 0;
    counters_reset(&queue->counters);
    queue->trace = NULL;
    if (capacity <= 0) {
        return false;
    }
    queue->items = pitiq_malloc(sizeof(QueueItem) * (size_t)capacity);
    if (queue->items == NULL) {
        return false;
    }
    queue->capacity = capacity;
    queue->counters.allocations++;
    return true;
}

void circular_queue_destroy(CircularQueue *queue)
{
    if (queue->items != NULL) {
        queue->counters.frees++;
    }
    pitiq_free(queue->items);
    queue->items = NULL;
    queue->capacity = 0;
    queue->front = 0;
    queue->count = 0;
}

bool circular_queue_is_empty(const CircularQueue *queue) { return queue->count == 0; }
bool circular_queue_is_full(const CircularQueue *queue) { return queue->count == queue->capacity; }

/* @lab:begin circular_queue_enqueue */
bool circular_queue_enqueue(CircularQueue *queue, QueueItem item)
{
    if (queue->capacity <= 0) {
        return false;                        /* destroyed or never created: nothing to wrap round */
    }
    if (queue->count == queue->capacity) {
        if (queue->mode == CQ_REJECT_WHEN_FULL) {
            trace_step(queue->trace, __FILE__, __LINE__, "Every slot is used: enqueue refused", -1, -1);
            return false;
        }
        /* Overwrite mode: drop the oldest item to make room. */
        queue->front = (queue->front + 1) % queue->capacity;
        queue->count--;
        queue->overwritten++;
        trace_step(queue->trace, __FILE__, __LINE__, "Full: front moves on, dropping the oldest item", queue->front, -1);
    }
    int32_t rear = (queue->front + queue->count) % queue->capacity;  /* wraps to 0 */
    queue->items[rear] = item;
    queue->counters.element_moves++;
    queue->count++;
    trace_step(queue->trace, __FILE__, __LINE__, "rear = (front + count) % capacity; write the item", rear, -1);
    return true;
}
/* @lab:end */

/* @lab:begin circular_queue_dequeue */
bool circular_queue_dequeue(CircularQueue *queue, QueueItem *out)
{
    if (queue->count == 0) {
        trace_step(queue->trace, __FILE__, __LINE__, "count == 0: queue is empty", -1, -1);
        return false;
    }
    *out = queue->items[queue->front];
    queue->counters.element_moves++;
    trace_step(queue->trace, __FILE__, __LINE__, "Read the item at front", queue->front, -1);
    queue->front = (queue->front + 1) % queue->capacity;  /* front wraps around too */
    queue->count--;
    trace_step(queue->trace, __FILE__, __LINE__, "front = (front + 1) % capacity", queue->front, -1);
    return true;
}
/* @lab:end */

bool circular_queue_get(const CircularQueue *queue, int32_t position, QueueItem *out)
{
    if (position < 0 || position >= queue->count) {
        return false;
    }
    *out = queue->items[(queue->front + position) % queue->capacity];
    return true;
}

void circular_queue_clear(CircularQueue *queue)
{
    queue->front = 0;
    queue->count = 0;
}

void circular_queue_to_json(const CircularQueue *queue, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "circular_queue");
    json_key_int(out, "capacity", queue->capacity);
    json_key_int(out, "front", queue->front);
    json_key_int(out, "count", queue->count);
    json_key_int(out, "rear", queue->count == 0 ? -1 : (queue->front + queue->count - 1) % queue->capacity);
    json_key_int(out, "overwritten", queue->overwritten);
    json_key(out, "slots");
    json_begin_array(out);
    for (int32_t slot = 0; slot < queue->capacity; slot++) {
        /* A slot is in use if its distance from front is less than count. */
        int32_t distance = (slot - queue->front + queue->capacity) % queue->capacity;
        if (distance < queue->count) {
            json_begin_object(out);
            json_key_int(out, "slot", slot);
            json_key_int(out, "value", queue->items[slot].value);
            json_key_int(out, "timeUs", queue->items[slot].time_us);
            json_end_object(out);
        } else {
            json_null(out);
        }
    }
    json_end_array(out);
    json_end_object(out);
}

void circular_queue_snapshot(const void *queue, JsonWriter *out)
{
    circular_queue_to_json((const CircularQueue *)queue, out);
}
