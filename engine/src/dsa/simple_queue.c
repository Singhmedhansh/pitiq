#include "pitiq/dsa/simple_queue.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

bool simple_queue_create(SimpleQueue *queue, int32_t capacity)
{
    queue->items = NULL;
    queue->capacity = 0;
    queue->front = 0;
    queue->rear = -1;
    queue->false_full_events = 0;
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

void simple_queue_destroy(SimpleQueue *queue)
{
    if (queue->items != NULL) {
        queue->counters.frees++;
    }
    pitiq_free(queue->items);
    queue->items = NULL;
    queue->capacity = 0;
    queue->front = 0;
    queue->rear = -1;
}

bool simple_queue_is_empty(const SimpleQueue *queue)
{
    return queue->rear < queue->front;
}

int32_t simple_queue_size(const SimpleQueue *queue)
{
    return simple_queue_is_empty(queue) ? 0 : queue->rear - queue->front + 1;
}

/* @lab:begin simple_queue_enqueue */
bool simple_queue_enqueue(SimpleQueue *queue, QueueItem item)
{
    if (queue->rear == queue->capacity - 1) {
        if (queue->front > 0) {
            queue->false_full_events++;      /* free slots exist before front, but cannot be used */
        }
        trace_step(queue->trace, __FILE__, __LINE__, "rear is at the last slot: queue reports full", -1, -1);
        return false;
    }
    queue->rear++;                           /* move rear forward */
    queue->items[queue->rear] = item;        /* write the item at rear */
    queue->counters.element_moves++;
    trace_step(queue->trace, __FILE__, __LINE__, "rear++ then items[rear] = item", queue->rear, -1);
    return true;
}
/* @lab:end */

/* @lab:begin simple_queue_dequeue */
bool simple_queue_dequeue(SimpleQueue *queue, QueueItem *out)
{
    if (simple_queue_is_empty(queue)) {
        trace_step(queue->trace, __FILE__, __LINE__, "front > rear: queue is empty", -1, -1);
        return false;
    }
    *out = queue->items[queue->front];       /* read the oldest item */
    queue->counters.element_moves++;
    trace_step(queue->trace, __FILE__, __LINE__, "Read items[front]", queue->front, -1);
    queue->front++;                          /* the next item becomes the front */
    if (queue->front > queue->rear) {
        queue->front = 0;                    /* empty again: start over at index 0 */
        queue->rear = -1;
    }
    trace_step(queue->trace, __FILE__, __LINE__, "front++ (reset to 0 when the queue empties)", queue->front, -1);
    return true;
}
/* @lab:end */

bool simple_queue_peek(const SimpleQueue *queue, QueueItem *out)
{
    if (simple_queue_is_empty(queue)) {
        return false;
    }
    *out = queue->items[queue->front];
    return true;
}

void simple_queue_clear(SimpleQueue *queue)
{
    queue->front = 0;
    queue->rear = -1;
}

void simple_queue_to_json(const SimpleQueue *queue, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "simple_queue");
    json_key_int(out, "capacity", queue->capacity);
    json_key_int(out, "front", queue->front);
    json_key_int(out, "rear", queue->rear);
    json_key_int(out, "falseFull", queue->false_full_events);
    json_key(out, "items");
    json_begin_array(out);
    for (int32_t i = queue->front; i <= queue->rear; i++) {
        json_begin_object(out);
        json_key_int(out, "index", i);
        json_key_int(out, "value", queue->items[i].value);
        json_key_int(out, "timeUs", queue->items[i].time_us);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void simple_queue_snapshot(const void *queue, JsonWriter *out)
{
    simple_queue_to_json((const SimpleQueue *)queue, out);
}
