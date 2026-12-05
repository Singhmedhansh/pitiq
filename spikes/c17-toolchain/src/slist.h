/* slist.h — singly linked list of 32-bit integers.
 * Ownership: the list owns every node; slist_destroy() frees them all. */
#ifndef PITIQ_SLIST_H
#define PITIQ_SLIST_H
#include <stdbool.h>
#include <stdint.h>

typedef struct SListNode {
    int32_t value;
    struct SListNode *next;
} SListNode;

typedef struct SList {
    SListNode *head;
    SListNode *tail;      /* kept so append is O(1) */
    int32_t    size;
} SList;

void    slist_init(SList *list);
bool    slist_append(SList *list, int32_t value);        /* O(1); false if out of memory */
bool    slist_remove_first(SList *list, int32_t value);  /* O(n) */
bool    slist_contains(const SList *list, int32_t value);/* O(n) */
int32_t slist_copy_to_array(const SList *list, int32_t *out, int32_t capacity); /* O(n) */
void    slist_destroy(SList *list);                      /* O(n) */
#endif
