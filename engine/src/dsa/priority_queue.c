#include "pitiq/dsa/priority_queue.h"

bool priority_queue_create(PriorityQueue *queue, int32_t initial_capacity)
{
    queue->next_sequence = 0;
    return binary_heap_create(&queue->heap, HEAP_MIN, initial_capacity, 0);
}

void priority_queue_destroy(PriorityQueue *queue)
{
    binary_heap_destroy(&queue->heap);
}

/* @lab:begin priority_queue_push */
bool priority_queue_push(PriorityQueue *queue, int64_t time_us, int32_t event_class,
                         int32_t car_id, int32_t payload)
{
    HeapItem item;
    item.primary = time_us;              /* earliest time first */
    item.secondary = event_class;        /* then race control before cars */
    item.tertiary = car_id;              /* then lower car id */
    item.sequence = queue->next_sequence;/* then whichever was inserted first */
    item.payload = payload;
    queue->next_sequence++;
    return binary_heap_insert(&queue->heap, item);
}
/* @lab:end */

bool priority_queue_pop(PriorityQueue *queue, HeapItem *out)
{
    return binary_heap_extract(&queue->heap, out);
}

bool priority_queue_peek(const PriorityQueue *queue, HeapItem *out)
{
    return binary_heap_peek(&queue->heap, out);
}

int32_t priority_queue_size(const PriorityQueue *queue)
{
    return queue->heap.size;
}

void priority_queue_clear(PriorityQueue *queue)
{
    binary_heap_clear(&queue->heap);
    queue->next_sequence = 0;
}
