#include "pitiq/dsa/slist.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

void slist_init(SList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
    list->next_id = 0;
    counters_reset(&list->counters);
    list->trace = NULL;
}

static SListNode *new_node(SList *list, PitStop stop)
{
    SListNode *node = pitiq_malloc(sizeof *node);
    if (node == NULL) {
        return NULL;
    }
    node->id = list->next_id;
    list->next_id++;
    node->stop = stop;
    node->next = NULL;
    list->counters.allocations++;
    return node;
}

/* @lab:begin slist_append */
bool slist_append(SList *list, PitStop stop)
{
    SListNode *node = new_node(list, stop);
    if (node == NULL) {
        return false;                         /* list unchanged */
    }
    trace_step(list->trace, __FILE__, __LINE__, "Allocate a new node for the stop", node->id, -1);

    list->size++;                             /* counted from here, so every step's size matches its links */
    if (list->tail == NULL) {
        list->head = node;                    /* empty list: node is head and tail */
        list->counters.pointer_writes++;
        trace_step(list->trace, __FILE__, __LINE__, "List was empty: head points to the new node", node->id, -1);
    } else {
        list->tail->next = node;              /* old tail now links to the new node */
        list->counters.pointer_writes++;
        trace_step(list->trace, __FILE__, __LINE__, "Old tail's next points to the new node", list->tail->id, node->id);
    }
    list->tail = node;
    list->counters.pointer_writes++;
    trace_step(list->trace, __FILE__, __LINE__, "Tail moves to the new node", node->id, -1);
    return true;
}
/* @lab:end */

/* @lab:begin slist_insert_at */
bool slist_insert_at(SList *list, int32_t position, PitStop stop)
{
    if (position < 0 || position > list->size) {
        return false;
    }
    if (position == list->size) {
        return slist_append(list, stop);
    }
    SListNode *node = new_node(list, stop);
    if (node == NULL) {
        return false;
    }
    list->size++;
    if (position == 0) {
        node->next = list->head;              /* new node points at old head */
        list->head = node;                    /* head moves to new node */
        list->counters.pointer_writes += 2;
        trace_step(list->trace, __FILE__, __LINE__, "Insert at the head", node->id, -1);
    } else {
        SListNode *previous = list->head;
        for (int32_t i = 0; i < position - 1; i++) {
            previous = previous->next;        /* walk to the node before the gap */
            list->counters.node_visits++;
        }
        node->next = previous->next;
        previous->next = node;
        list->counters.pointer_writes += 2;
        trace_step(list->trace, __FILE__, __LINE__, "Link the new node after its predecessor", previous->id, node->id);
    }
    return true;
}
/* @lab:end */

/* @lab:begin slist_delete_lap */
bool slist_delete_lap(SList *list, int32_t lap)
{
    SListNode *previous = NULL;
    SListNode *current = list->head;

    while (current != NULL) {
        list->counters.node_visits++;
        list->counters.comparisons++;
        trace_step(list->trace, __FILE__, __LINE__, "Compare this node's lap with the target", current->id, -1);
        if (current->stop.lap == lap) {
            break;
        }
        previous = current;
        current = current->next;
    }
    if (current == NULL) {
        trace_step(list->trace, __FILE__, __LINE__, "Reached NULL: lap not found", -1, -1);
        return false;
    }

    if (previous == NULL) {
        list->head = current->next;           /* deleting the head */
    } else {
        previous->next = current->next;       /* bypass the deleted node */
    }
    list->counters.pointer_writes++;
    if (current == list->tail) {
        list->tail = previous;                /* deleting the tail */
        list->counters.pointer_writes++;
    }
    list->size--;
    trace_step(list->trace, __FILE__, __LINE__, "Unlink the node from the chain", previous == NULL ? -1 : previous->id, current->id);
    pitiq_free(current);
    list->counters.frees++;
    trace_step(list->trace, __FILE__, __LINE__, "Free the node's memory", -1, -1);
    return true;
}
/* @lab:end */

/* @lab:begin slist_find_lap */
SListNode *slist_find_lap(SList *list, int32_t lap)
{
    for (SListNode *node = list->head; node != NULL; node = node->next) {
        list->counters.node_visits++;
        list->counters.comparisons++;
        trace_step(list->trace, __FILE__, __LINE__, "Visit node and compare its lap", node->id, -1);
        if (node->stop.lap == lap) {
            return node;
        }
    }
    return NULL;
}
/* @lab:end */

int32_t slist_to_array(const SList *list, PitStop *out, int32_t capacity)
{
    int32_t count = 0;
    for (const SListNode *node = list->head; node != NULL && count < capacity; node = node->next) {
        out[count] = node->stop;
        count++;
    }
    return count;
}

void slist_destroy(SList *list)
{
    SListNode *current = list->head;
    while (current != NULL) {
        SListNode *next = current->next;      /* remember before freeing */
        pitiq_free(current);
        list->counters.frees++;
        current = next;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

bool slist_check(const SList *list)
{
    int32_t count = 0;
    const SListNode *last = NULL;
    for (const SListNode *node = list->head; node != NULL; node = node->next) {
        count++;
        last = node;
        if (count > list->size) {
            return false;                     /* longer than size, or a cycle */
        }
    }
    if (count != list->size || last != list->tail) {
        return false;
    }
    return list->size != 0 || (list->head == NULL && list->tail == NULL);
}

void slist_to_json(const SList *list, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "slist");
    json_key_int(out, "size", list->size);
    json_key_int(out, "head", list->head == NULL ? -1 : list->head->id);
    json_key_int(out, "tail", list->tail == NULL ? -1 : list->tail->id);
    json_key(out, "nodes");
    json_begin_array(out);
    int32_t emitted = 0;
    for (const SListNode *node = list->head; node != NULL && emitted <= list->size; node = node->next, emitted++) {
        json_begin_object(out);
        json_key_int(out, "id", node->id);
        json_key_int(out, "next", node->next == NULL ? -1 : node->next->id);
        json_key_int(out, "lap", node->stop.lap);
        json_key_string(out, "off", compound_name(node->stop.tyre_off));
        json_key_string(out, "on", compound_name(node->stop.tyre_on));
        json_key_int(out, "offAge", node->stop.tyre_off_age);
        json_key_int(out, "stationaryUs", node->stop.stationary_us);
        json_key_int(out, "lossUs", node->stop.total_loss_us);
        json_key_int(out, "conditions", (int64_t)node->stop.conditions);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void slist_snapshot(const void *list, JsonWriter *out)
{
    slist_to_json((const SList *)list, out);
}
