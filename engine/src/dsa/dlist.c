#include "pitiq/dsa/dlist.h"

#include "pitiq/adt/driver.h"
#include "pitiq/core/memory.h"

#include <stddef.h>
#include <string.h>

void dlist_init(DList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
    list->next_id = 0;
    counters_reset(&list->counters);
    list->trace = NULL;
    list->active[0] = NULL;
    list->active[1] = NULL;
}

void dlist_destroy(DList *list)
{
    DListNode *current = list->head;
    while (current != NULL) {
        DListNode *next = current->next;
        pitiq_free(current);
        list->counters.frees++;
        current = next;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

static DListNode *new_node(DList *list, struct Driver *driver)
{
    DListNode *node = pitiq_malloc(sizeof *node);
    if (node == NULL) {
        return NULL;
    }
    list->counters.allocations++;
    node->id = list->next_id;
    list->next_id++;
    node->driver = driver;
    node->prev = NULL;
    node->next = NULL;
    return node;
}

/* @lab:begin dlist_insert_after */
DListNode *dlist_insert_after(DList *list, DListNode *after, struct Driver *driver)
{
    DListNode *node = new_node(list, driver);
    if (node == NULL) {
        return NULL;
    }
    if (after == NULL) {                     /* insert at the head */
        node->next = list->head;
        if (list->head != NULL) {
            list->head->prev = node;
        } else {
            list->tail = node;               /* list was empty */
        }
        list->head = node;
    } else {
        node->prev = after;                  /* new node sits between after and after->next */
        node->next = after->next;
        if (after->next != NULL) {
            after->next->prev = node;
        } else {
            list->tail = node;               /* inserted after the old tail */
        }
        after->next = node;
    }
    list->counters.pointer_writes += 4;
    list->size++;
    trace_step(list->trace, __FILE__, __LINE__, "Link the new node to both neighbours", node->id, -1);
    return node;
}
/* @lab:end */

DListNode *dlist_push_back(DList *list, struct Driver *driver)
{
    return dlist_insert_after(list, list->tail, driver);
}

/* @lab:begin dlist_unlink */
void dlist_unlink(DList *list, DListNode *node)
{
    list->active[0] = node;                  /* (only for the visualiser) */
    trace_step(list->trace, __FILE__, __LINE__, "Remove this node (e.g. a retired car)", node->id, -1);
    if (node->prev != NULL) {
        node->prev->next = node->next;       /* predecessor skips over the node */
    } else {
        list->head = node->next;             /* node was the head */
    }
    if (node->next != NULL) {
        node->next->prev = node->prev;       /* successor points back past the node */
    } else {
        list->tail = node->prev;             /* node was the tail */
    }
    list->counters.pointer_writes += 2;
    trace_step(list->trace, __FILE__, __LINE__, "Neighbours now point at each other", node->prev == NULL ? -1 : node->prev->id,
               node->next == NULL ? -1 : node->next->id);
    list->active[0] = NULL;
    pitiq_free(node);
    list->counters.frees++;
    list->size--;
}
/* @lab:end */

/* @lab:begin dlist_swap_adjacent */
void dlist_swap_adjacent(DList *list, DListNode *front, DListNode *back)
{
    /* Before:  before <-> front <-> back <-> after
       After:   before <-> back <-> front <-> after   */
    DListNode *before = front->prev;
    DListNode *after = back->next;
    list->active[0] = front;                 /* (only for the visualiser) */
    list->active[1] = back;
    trace_step(list->trace, __FILE__, __LINE__, "Overtake: the car behind passes the car in front", back->id, front->id);

    if (before != NULL) {
        before->next = back;                 /* the car ahead of both now precedes back */
    } else {
        list->head = back;                   /* back takes the lead */
    }
    back->prev = before;
    list->counters.pointer_writes += 2;
    trace_step(list->trace, __FILE__, __LINE__, "before->next = back; back->prev = before", back->id, -1);

    back->next = front;                      /* back now points forward... */
    front->prev = back;                      /* ...and front points back to it */
    list->counters.pointer_writes += 2;
    trace_step(list->trace, __FILE__, __LINE__, "back->next = front; front->prev = back", back->id, front->id);

    front->next = after;
    if (after != NULL) {
        after->prev = front;
    } else {
        list->tail = front;                  /* front is now last */
    }
    list->counters.pointer_writes += 2;
    trace_step(list->trace, __FILE__, __LINE__, "front->next = after; after->prev = front", front->id, -1);
    list->active[0] = NULL;
    list->active[1] = NULL;
}
/* @lab:end */

/* @lab:begin dlist_find_code */
DListNode *dlist_find_code(DList *list, const char *code)
{
    for (DListNode *node = list->head; node != NULL; node = node->next) {
        list->counters.node_visits++;
        list->counters.comparisons++;
        if (strcmp(node->driver->code, code) == 0) {
            return node;                     /* found after visiting k nodes: O(n) */
        }
    }
    return NULL;
}
/* @lab:end */

int32_t dlist_position_of(const DList *list, const DListNode *node)
{
    int32_t position = 1;
    for (const DListNode *current = list->head; current != NULL; current = current->next) {
        if (current == node) {
            return position;
        }
        position++;
    }
    return -1;
}

bool dlist_check(const DList *list)
{
    int32_t forward = 0;
    const DListNode *previous = NULL;
    for (const DListNode *node = list->head; node != NULL; node = node->next) {
        if (node->prev != previous) {
            return false;                    /* back pointer disagrees */
        }
        previous = node;
        forward++;
        if (forward > list->size) {
            return false;
        }
    }
    if (previous != list->tail || forward != list->size) {
        return false;
    }
    int32_t backward = 0;
    for (const DListNode *node = list->tail; node != NULL; node = node->prev) {
        backward++;
        if (backward > list->size) {
            return false;
        }
    }
    return backward == list->size;
}

/* Collects every node reachable from head, tail or the nodes being rewired,
   following prev and next. Works even in the middle of a swap, when the
   pointers briefly form a loop, and never visits a node twice. */
#define SNAPSHOT_LIMIT 64
static int32_t collect_nodes(const DList *list, const DListNode **found)
{
    int32_t count = 0;
    const DListNode *roots[4] = {list->head, list->active[0], list->active[1], list->tail};
    for (int32_t r = 0; r < 4; r++) {
        const DListNode *node = roots[r];
        while (node != NULL && count < SNAPSHOT_LIMIT) {
            bool seen = false;
            for (int32_t i = 0; i < count; i++) {
                seen = seen || found[i] == node;
            }
            if (seen) {
                break;
            }
            found[count++] = node;
            node = r == 3 ? node->prev : node->next;  /* forward from head/active, backward from tail */
        }
    }
    return count;
}

void dlist_to_json(const DList *list, JsonWriter *out)
{
    const DListNode *found[SNAPSHOT_LIMIT];
    int32_t count = collect_nodes(list, found);
    json_begin_object(out);
    json_key_string(out, "kind", "dlist");
    json_key_int(out, "size", list->size);
    json_key_int(out, "head", list->head == NULL ? -1 : list->head->id);
    json_key_int(out, "tail", list->tail == NULL ? -1 : list->tail->id);
    json_key_bool(out, "truncated", count < list->size);   /* drawings show at most SNAPSHOT_LIMIT nodes */
    json_key(out, "nodes");
    json_begin_array(out);
    for (int32_t i = 0; i < count; i++) {
        const DListNode *node = found[i];
        json_begin_object(out);
        json_key_int(out, "id", node->id);
        json_key_int(out, "prev", node->prev == NULL ? -1 : node->prev->id);
        json_key_int(out, "next", node->next == NULL ? -1 : node->next->id);
        json_key_int(out, "driverId", node->driver->id);
        json_key_string(out, "code", node->driver->code);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void dlist_snapshot(const void *list, JsonWriter *out)
{
    dlist_to_json((const DList *)list, out);
}
