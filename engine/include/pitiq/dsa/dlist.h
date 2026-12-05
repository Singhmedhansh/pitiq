/*
 * dlist.h — DOUBLY LINKED LIST of drivers: the live race standings.
 *
 *   head <-> [P1 VAR] <-> [P2 OKA] <-> [P3 LIN] <-> tail
 *
 * Each node knows the node before it (prev) and after it (next). That is
 * what makes the two operations the race needs every second O(1):
 *   - an overtake swaps two neighbouring nodes (4–6 pointer updates), and
 *   - a retirement unlinks a node without searching for its predecessor.
 *
 * Ownership: the list owns its nodes. It does NOT own the Driver structs;
 * they belong to the Race. Each driver also remembers its own node so the
 * engine can find it in O(1) (see Race.standings_node).
 */
#ifndef PITIQ_DSA_DLIST_H
#define PITIQ_DSA_DLIST_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

struct Driver;

typedef struct DListNode {
    int32_t           id;
    struct Driver    *driver;   /* not owned */
    struct DListNode *prev;
    struct DListNode *next;
} DListNode;

typedef struct DList {
    DListNode *head;
    DListNode *tail;
    int32_t    size;
    int32_t    next_id;
    OpCounters counters;
    Trace     *trace;
    DListNode *active[2];      /* nodes being rewired right now (for snapshots taken mid-operation) */
} DList;

void       dlist_init(DList *list);
void       dlist_destroy(DList *list);                                    /* O(n) */
DListNode *dlist_push_back(DList *list, struct Driver *driver);           /* O(1); NULL if out of memory */
DListNode *dlist_insert_after(DList *list, DListNode *after, struct Driver *driver); /* O(1); after NULL = at head */
void       dlist_unlink(DList *list, DListNode *node);                    /* O(1); frees the node */
void       dlist_swap_adjacent(DList *list, DListNode *front, DListNode *back); /* O(1); back must be front->next */
DListNode *dlist_find_code(DList *list, const char *code);                /* O(n) linear search */
int32_t    dlist_position_of(const DList *list, const DListNode *node);   /* O(n); 1-based */
bool       dlist_check(const DList *list);                                /* every prev/next pair agrees */
void       dlist_to_json(const DList *list, JsonWriter *out);
void       dlist_snapshot(const void *list, JsonWriter *out);

#endif
