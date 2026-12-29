#include "pitiq/dsa/clist.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

void clist_init(CList *list)
{
    list->last = NULL;
    list->size = 0;
    list->next_id = 0;
    counters_reset(&list->counters);
    list->trace = NULL;
}

void clist_destroy(CList *list)
{
    if (list->last == NULL) {
        return;
    }
    CListNode *current = list->last->next;   /* start at the first node */
    list->last->next = NULL;                 /* break the ring so the loop ends */
    while (current != NULL) {
        CListNode *next = current->next;
        pitiq_free(current);
        list->counters.frees++;
        current = next;
    }
    list->last = NULL;
    list->size = 0;
}

/* @lab:begin clist_append */
bool clist_append(CList *list, Sector sector)
{
    CListNode *node = pitiq_malloc(sizeof *node);
    if (node == NULL) {
        return false;
    }
    list->counters.allocations++;
    node->id = list->next_id;
    list->next_id++;
    node->sector = sector;

    CListNode *old_last = list->last;
    if (old_last == NULL) {
        node->next = node;                   /* a single node points to itself */
    } else {
        node->next = old_last->next;         /* new node points to the first node */
        old_last->next = node;               /* old last points to the new node */
    }
    list->last = node;                       /* the new node is now the last */
    list->counters.pointer_writes += 3;
    list->size++;
    if (old_last == NULL) {
        trace_step(list->trace, __FILE__, __LINE__, "First node: its next points to itself", node->id, -1);
    } else {
        trace_step(list->trace, __FILE__, __LINE__, "New node joins the ring after the old last", old_last->id, node->id);
    }
    return true;
}
/* @lab:end */

/* @lab:begin clist_delete_index */
bool clist_delete_index(CList *list, int32_t index)
{
    if (list->last == NULL) {
        return false;
    }
    CListNode *previous = list->last;
    CListNode *current = list->last->next;
    for (int32_t visited = 0; visited < list->size; visited++) {
        list->counters.node_visits++;
        list->counters.comparisons++;
        if (current->sector.index == index) {
            if (current == previous) {
                list->last = NULL;           /* it was the only node */
            } else {
                previous->next = current->next;  /* bypass the node */
                if (current == list->last) {
                    list->last = previous;
                }
            }
            list->counters.pointer_writes++;
            list->size--;                    /* before the snapshot, so it shows the ring as it now is */
            trace_step(list->trace, __FILE__, __LINE__, "Predecessor now skips the deleted node",
                       list->last == NULL ? -1 : previous->id, current->id);
            pitiq_free(current);
            list->counters.frees++;
            return true;
        }
        previous = current;
        current = current->next;
    }
    return false;                            /* went once round: not found */
}
/* @lab:end */

CListNode *clist_first(const CList *list)
{
    return list->last == NULL ? NULL : list->last->next;
}

CListNode *clist_find_index(CList *list, int32_t index)
{
    CListNode *node = clist_first(list);
    for (int32_t visited = 0; visited < list->size; visited++) {
        list->counters.node_visits++;
        if (node->sector.index == index) {
            return node;
        }
        node = node->next;
    }
    return NULL;
}

/* @lab:begin clist_advance */
CListNode *clist_advance(CList *list, CListNode *node)
{
    list->counters.node_visits++;
    trace_step(list->trace, __FILE__, __LINE__, "Follow next: after the last sector comes the first", node->next->id, -1);
    return node->next;                       /* never NULL in a circular list */
}
/* @lab:end */

bool clist_check(const CList *list)
{
    if (list->last == NULL) {
        return list->size == 0;
    }
    /* Walking from the first node, `last` must be reached at step size - 1
       and not before, and one more step must return to the first node. */
    const CListNode *first = list->last->next;
    const CListNode *node = first;
    for (int32_t i = 0; i < list->size; i++) {
        if (node == NULL || (node == list->last) != (i == list->size - 1)) {
            return false;
        }
        node = node->next;
    }
    return node == first;
}

void clist_to_json(const CList *list, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "clist");
    json_key_int(out, "size", list->size);
    json_key_int(out, "last", list->last == NULL ? -1 : list->last->id);
    json_key(out, "nodes");
    json_begin_array(out);
    const CListNode *node = clist_first(list);
    for (int32_t i = 0; i < list->size; i++) {
        json_begin_object(out);
        json_key_int(out, "id", node->id);
        json_key_int(out, "next", node->next->id);
        json_key_int(out, "index", node->sector.index);
        json_key_string(out, "name", node->sector.name);
        json_key_int(out, "lengthM", node->sector.length_m);
        json_key_int(out, "sharePpm", node->sector.share_ppm);
        json_end_object(out);
        node = node->next;
    }
    json_end_array(out);
    json_end_object(out);
}

void clist_snapshot(const void *list, JsonWriter *out)
{
    clist_to_json((const CList *)list, out);
}
