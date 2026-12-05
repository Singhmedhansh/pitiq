/*
 * clist.h — CIRCULAR LINKED LIST of circuit sectors.
 *
 *        +-> [S1] -> [S2] -> [S3] --+
 *        +--------------------------+
 *
 * The last node points back to the first, so a car that finishes sector 3
 * simply follows `next` and is in sector 1 of the next lap. There is no NULL
 * at the end. The list stores a pointer to the LAST node: last->next is the
 * first node, so both ends are reachable in O(1).
 *
 * Ownership: the list owns its nodes; Sector values are copied in.
 */
#ifndef PITIQ_DSA_CLIST_H
#define PITIQ_DSA_CLIST_H

#include "pitiq/adt/sector.h"
#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct CListNode {
    int32_t           id;
    Sector            sector;
    struct CListNode *next;
} CListNode;

typedef struct CList {
    CListNode *last;       /* last->next is the first node; NULL when empty */
    int32_t    size;
    int32_t    next_id;
    OpCounters counters;
    Trace     *trace;
} CList;

void       clist_init(CList *list);
void       clist_destroy(CList *list);                      /* O(n) */
bool       clist_append(CList *list, Sector sector);        /* O(1): insert after last */
bool       clist_delete_index(CList *list, int32_t index);  /* O(n): delete the sector with this index */
CListNode *clist_first(const CList *list);                  /* O(1) */
CListNode *clist_find_index(CList *list, int32_t index);    /* O(n) */
CListNode *clist_advance(CList *list, CListNode *node);     /* O(1): next sector, wrapping */
bool       clist_check(const CList *list);
void       clist_to_json(const CList *list, JsonWriter *out);
void       clist_snapshot(const void *list, JsonWriter *out);

#endif
