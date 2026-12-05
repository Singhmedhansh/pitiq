#include "pitiq/dsa/linked_stack.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

void linked_stack_init(LinkedStack *stack)
{
    stack->top = NULL;
    stack->size = 0;
    stack->next_id = 0;
    counters_reset(&stack->counters);
    stack->trace = NULL;
}

void linked_stack_destroy(LinkedStack *stack)
{
    while (stack->top != NULL) {
        LinkedStackNode *below = stack->top->below;
        pitiq_free(stack->top);
        stack->counters.frees++;
        stack->top = below;
    }
    stack->size = 0;
}

/* @lab:begin linked_stack_push */
bool linked_stack_push(LinkedStack *stack, StackItem item)
{
    LinkedStackNode *node = pitiq_malloc(sizeof *node);
    if (node == NULL) {
        return false;                        /* stack unchanged */
    }
    stack->counters.allocations++;
    node->id = stack->next_id;
    stack->next_id++;
    node->item = item;
    trace_step(stack->trace, __FILE__, __LINE__, "Allocate a node holding the item", node->id, -1);
    node->below = stack->top;                /* new node points at the old top */
    stack->top = node;                       /* top now points at the new node */
    stack->counters.pointer_writes += 2;
    stack->size++;
    trace_step(stack->trace, __FILE__, __LINE__, "node->below = top; top = node", node->id, -1);
    return true;
}
/* @lab:end */

/* @lab:begin linked_stack_pop */
bool linked_stack_pop(LinkedStack *stack, StackItem *out)
{
    if (stack->top == NULL) {
        trace_step(stack->trace, __FILE__, __LINE__, "Stack is empty: nothing to pop", -1, -1);
        return false;
    }
    LinkedStackNode *old_top = stack->top;
    *out = old_top->item;
    trace_step(stack->trace, __FILE__, __LINE__, "Copy the item out of the top node", old_top->id, -1);
    stack->top = old_top->below;             /* top moves down one node */
    stack->counters.pointer_writes++;
    pitiq_free(old_top);
    stack->counters.frees++;
    stack->size--;
    trace_step(stack->trace, __FILE__, __LINE__, "top = top->below; free the old node", stack->top == NULL ? -1 : stack->top->id, -1);
    return true;
}
/* @lab:end */

bool linked_stack_peek(const LinkedStack *stack, StackItem *out)
{
    if (stack->top == NULL) {
        return false;
    }
    *out = stack->top->item;
    return true;
}

bool linked_stack_is_empty(const LinkedStack *stack) { return stack->top == NULL; }

void linked_stack_to_json(const LinkedStack *stack, JsonWriter *out)
{
    char description[48];
    json_begin_object(out);
    json_key_string(out, "kind", "linked_stack");
    json_key_int(out, "size", stack->size);
    json_key_int(out, "top", stack->top == NULL ? -1 : stack->top->id);
    json_key(out, "nodes");
    json_begin_array(out);
    int32_t emitted = 0;
    for (const LinkedStackNode *node = stack->top; node != NULL && emitted <= stack->size; node = node->below, emitted++) {
        json_begin_object(out);
        json_key_int(out, "id", node->id);
        json_key_int(out, "below", node->below == NULL ? -1 : node->below->id);
        json_key_int(out, "value", node->item.value);
        strategy_plan_describe(&node->item.plan, description, (int32_t)sizeof description);
        json_key_string(out, "plan", description);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void linked_stack_snapshot(const void *stack, JsonWriter *out)
{
    linked_stack_to_json((const LinkedStack *)stack, out);
}
