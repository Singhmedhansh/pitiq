/*
 * slist.h — SINGLY LINKED LIST of pit stops.
 *
 * Use in PitIQ: every driver keeps the history of his pit stops in one of
 * these lists. A new stop is appended at the tail as it happens.
 *
 *   head -> [lap 18] -> [lap 35] -> NULL
 *                          ^ tail
 *
 * Ownership: the list owns its nodes (malloc'd by append/insert, freed by
 * delete/destroy). PitStop values are copied into the nodes.
 */
#ifndef PITIQ_DSA_SLIST_H
#define PITIQ_DSA_SLIST_H

#include "pitiq/adt/pit_stop.h"
#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct SListNode {
    int32_t           id;      /* stable id used by the visualiser */
    PitStop           stop;
    struct SListNode *next;
} SListNode;

typedef struct SList {
    SListNode *head;
    SListNode *tail;           /* kept so that append is O(1) */
    int32_t    size;
    int32_t    next_id;
    OpCounters counters;
    Trace     *trace;          /* optional, NULL when not tracing */
} SList;

void       slist_init(SList *list);                                   /* O(1) */
bool       slist_append(SList *list, PitStop stop);                   /* O(1) time; false if out of memory */
bool       slist_insert_at(SList *list, int32_t position, PitStop stop); /* O(n); position 0..size */
bool       slist_delete_lap(SList *list, int32_t lap);                /* O(n); deletes first stop on that lap */
SListNode *slist_find_lap(SList *list, int32_t lap);                  /* O(n); NULL if absent */
int32_t    slist_to_array(const SList *list, PitStop *out, int32_t capacity); /* O(n) traversal */
void       slist_destroy(SList *list);                                /* O(n); list becomes empty */
bool       slist_check(const SList *list);                            /* integrity check, O(n) */
void       slist_to_json(const SList *list, JsonWriter *out);
void       slist_snapshot(const void *list, JsonWriter *out);         /* for Trace */

#endif
