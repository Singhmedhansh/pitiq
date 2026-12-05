#include "slist.h"
#include "memory.h"
#include <stddef.h>

void slist_init(SList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

bool slist_append(SList *list, int32_t value)
{
    SListNode *new_node = pitiq_malloc(sizeof *new_node);
    if (new_node == NULL) {
        return false;                    /* list is left unchanged */
    }
    new_node->value = value;
    new_node->next  = NULL;

    if (list->tail == NULL) {            /* empty list */
        list->head = new_node;
    } else {
        list->tail->next = new_node;
    }
    list->tail = new_node;
    list->size++;
    return true;
}

bool slist_remove_first(SList *list, int32_t value)
{
    SListNode *previous = NULL;
    SListNode *current  = list->head;

    while (current != NULL && current->value != value) {
        previous = current;
        current  = current->next;
    }
    if (current == NULL) {
        return false;                    /* not found */
    }
    if (previous == NULL) {
        list->head = current->next;      /* removing the head */
    } else {
        previous->next = current->next;
    }
    if (current == list->tail) {
        list->tail = previous;           /* removing the tail */
    }
    pitiq_free(current);
    list->size--;
    return true;
}

bool slist_contains(const SList *list, int32_t value)
{
    for (const SListNode *node = list->head; node != NULL; node = node->next) {
        if (node->value == value) {
            return true;
        }
    }
    return false;
}

int32_t slist_copy_to_array(const SList *list, int32_t *out, int32_t capacity)
{
    int32_t count = 0;
    for (const SListNode *node = list->head; node != NULL && count < capacity; node = node->next) {
        out[count] = node->value;
        count++;
    }
    return count;
}

void slist_destroy(SList *list)
{
    SListNode *current = list->head;
    while (current != NULL) {
        SListNode *next = current->next; /* save before freeing */
        pitiq_free(current);
        current = next;
    }
    slist_init(list);
}
