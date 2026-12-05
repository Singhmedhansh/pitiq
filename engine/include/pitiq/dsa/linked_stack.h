/*
 * linked_stack.h — STACK implemented with a singly linked list.
 * Push and pop happen at the head, so both are O(1) and the stack can grow
 * until memory runs out (no fixed capacity).
 *
 *   top -> [c] -> [b] -> [a] -> NULL
 *
 * Use in PitIQ: the redo history of the Strategy Lab.
 * Ownership: the stack owns its nodes.
 */
#ifndef PITIQ_DSA_LINKED_STACK_H
#define PITIQ_DSA_LINKED_STACK_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"
#include "pitiq/dsa/items.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct LinkedStackNode {
    int32_t                 id;
    StackItem               item;
    struct LinkedStackNode *below;   /* the node pushed before this one */
} LinkedStackNode;

typedef struct LinkedStack {
    LinkedStackNode *top;
    int32_t          size;
    int32_t          next_id;
    OpCounters       counters;
    Trace           *trace;
} LinkedStack;

void linked_stack_init(LinkedStack *stack);
void linked_stack_destroy(LinkedStack *stack);                   /* O(n) */
bool linked_stack_push(LinkedStack *stack, StackItem item);      /* O(1); false if out of memory */
bool linked_stack_pop(LinkedStack *stack, StackItem *out);       /* O(1); false if empty */
bool linked_stack_peek(const LinkedStack *stack, StackItem *out);
bool linked_stack_is_empty(const LinkedStack *stack);
void linked_stack_to_json(const LinkedStack *stack, JsonWriter *out);
void linked_stack_snapshot(const void *stack, JsonWriter *out);

#endif
