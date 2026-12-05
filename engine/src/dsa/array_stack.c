#include "pitiq/dsa/array_stack.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

bool array_stack_create(ArrayStack *stack, int32_t capacity)
{
    stack->items = NULL;
    stack->capacity = 0;
    stack->top = -1;
    stack->peak_size = 0;
    counters_reset(&stack->counters);
    stack->trace = NULL;
    if (capacity <= 0) {
        return false;
    }
    stack->items = pitiq_malloc(sizeof(StackItem) * (size_t)capacity);
    if (stack->items == NULL) {
        return false;
    }
    stack->capacity = capacity;
    stack->counters.allocations++;
    return true;
}

void array_stack_destroy(ArrayStack *stack)
{
    if (stack->items != NULL) {
        stack->counters.frees++;
    }
    pitiq_free(stack->items);
    stack->items = NULL;
    stack->capacity = 0;
    stack->top = -1;
}

/* @lab:begin array_stack_push */
bool array_stack_push(ArrayStack *stack, StackItem item)
{
    if (stack->top == stack->capacity - 1) {
        trace_step(stack->trace, __FILE__, __LINE__, "Stack is full: overflow, push refused", -1, -1);
        return false;                        /* overflow */
    }
    stack->top++;                            /* move top up one slot */
    stack->items[stack->top] = item;         /* store the new item there */
    stack->counters.element_moves++;
    if (stack->top + 1 > stack->peak_size) {
        stack->peak_size = stack->top + 1;
    }
    trace_step(stack->trace, __FILE__, __LINE__, "top++ then items[top] = item", stack->top, -1);
    return true;
}
/* @lab:end */

/* @lab:begin array_stack_pop */
bool array_stack_pop(ArrayStack *stack, StackItem *out)
{
    if (stack->top == -1) {
        trace_step(stack->trace, __FILE__, __LINE__, "Stack is empty: underflow, nothing to pop", -1, -1);
        return false;                        /* underflow */
    }
    *out = stack->items[stack->top];         /* copy the top item out */
    stack->counters.element_moves++;
    trace_step(stack->trace, __FILE__, __LINE__, "Read items[top]", stack->top, -1);
    stack->top--;                            /* the slot below becomes the top */
    trace_step(stack->trace, __FILE__, __LINE__, "top-- : the item is removed", stack->top, -1);
    return true;
}
/* @lab:end */

bool array_stack_peek(const ArrayStack *stack, StackItem *out)
{
    if (stack->top == -1) {
        return false;
    }
    *out = stack->items[stack->top];
    return true;
}

bool array_stack_is_empty(const ArrayStack *stack) { return stack->top == -1; }
bool array_stack_is_full(const ArrayStack *stack) { return stack->top == stack->capacity - 1; }
int32_t array_stack_size(const ArrayStack *stack) { return stack->top + 1; }
void array_stack_clear(ArrayStack *stack) { stack->top = -1; }

void array_stack_to_json(const ArrayStack *stack, JsonWriter *out)
{
    char description[48];
    json_begin_object(out);
    json_key_string(out, "kind", "array_stack");
    json_key_int(out, "capacity", stack->capacity);
    json_key_int(out, "top", stack->top);
    json_key(out, "items");
    json_begin_array(out);
    for (int32_t i = 0; i <= stack->top; i++) {
        json_begin_object(out);
        json_key_int(out, "index", i);
        json_key_int(out, "value", stack->items[i].value);
        strategy_plan_describe(&stack->items[i].plan, description, (int32_t)sizeof description);
        json_key_string(out, "plan", description);
        json_key_int(out, "partialUs", stack->items[i].partial_time_us);
        json_key_int(out, "depth", stack->items[i].depth);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void array_stack_snapshot(const void *stack, JsonWriter *out)
{
    array_stack_to_json((const ArrayStack *)stack, out);
}
