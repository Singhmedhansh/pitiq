/*
 * array_stack.h — STACK implemented with a fixed-capacity array.
 *
 *   items: [ a | b | c |   |   ]      top = 2 (index of c)
 *
 * Use in PitIQ: the undo history of the Strategy Lab, the frontier of the
 * depth-first strategy search, and the depth-first circuit traversal.
 * Ownership: the stack owns its array (allocated once by array_stack_create).
 */
#ifndef PITIQ_DSA_ARRAY_STACK_H
#define PITIQ_DSA_ARRAY_STACK_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"
#include "pitiq/dsa/items.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct ArrayStack {
    StackItem *items;
    int32_t    capacity;
    int32_t    top;          /* index of the top item, -1 when empty */
    int32_t    peak_size;
    OpCounters counters;
    Trace     *trace;
} ArrayStack;

bool array_stack_create(ArrayStack *stack, int32_t capacity);  /* O(1) time, O(capacity) space */
void array_stack_destroy(ArrayStack *stack);
bool array_stack_push(ArrayStack *stack, StackItem item);      /* O(1); false if full (overflow) */
bool array_stack_pop(ArrayStack *stack, StackItem *out);       /* O(1); false if empty (underflow) */
bool array_stack_peek(const ArrayStack *stack, StackItem *out);/* O(1) */
bool array_stack_is_empty(const ArrayStack *stack);
bool array_stack_is_full(const ArrayStack *stack);
int32_t array_stack_size(const ArrayStack *stack);
void array_stack_clear(ArrayStack *stack);
void array_stack_to_json(const ArrayStack *stack, JsonWriter *out);
void array_stack_snapshot(const void *stack, JsonWriter *out);

#endif
