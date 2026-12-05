#include "pitiq/strategy/strategy_editor.h"

bool strategy_editor_create(StrategyEditor *editor, StrategyPlan initial)
{
    editor->current = initial;
    editor->dropped = 0;
    linked_stack_init(&editor->redo);
    return array_stack_create(&editor->undo, UNDO_CAPACITY);
}

void strategy_editor_destroy(StrategyEditor *editor)
{
    array_stack_destroy(&editor->undo);
    linked_stack_destroy(&editor->redo);
}

static StackItem item_for(StrategyPlan plan)
{
    StackItem item = stack_item_value(0);
    item.plan = plan;
    return item;
}

/* @lab:begin strategy_editor_apply */
bool strategy_editor_apply(StrategyEditor *editor, StrategyPlan plan)
{
    if (array_stack_is_full(&editor->undo)) {
        /* Forget the oldest edit: shift the array down by one (rare, O(capacity)). */
        for (int32_t i = 0; i < editor->undo.top; i++) {
            editor->undo.items[i] = editor->undo.items[i + 1];
        }
        editor->undo.top--;
        editor->dropped++;
    }
    if (!array_stack_push(&editor->undo, item_for(editor->current))) {
        return false;
    }
    linked_stack_destroy(&editor->redo);      /* a new edit makes the redo history invalid */
    editor->current = plan;
    return true;
}
/* @lab:end */

/* @lab:begin strategy_editor_undo */
bool strategy_editor_undo(StrategyEditor *editor)
{
    StackItem previous;
    if (array_stack_is_empty(&editor->undo)) {
        return false;
    }
    if (!linked_stack_push(&editor->redo, item_for(editor->current))) {
        return false;                         /* out of memory: nothing changed */
    }
    array_stack_pop(&editor->undo, &previous);
    editor->current = previous.plan;
    return true;
}

bool strategy_editor_redo(StrategyEditor *editor)
{
    StackItem next;
    if (linked_stack_is_empty(&editor->redo)) {
        return false;
    }
    linked_stack_pop(&editor->redo, &next);
    array_stack_push(&editor->undo, item_for(editor->current));
    editor->current = next.plan;
    return true;
}
/* @lab:end */

static void write_plan(JsonWriter *out, const StrategyPlan *plan)
{
    json_begin_object(out);
    json_key_int(out, "startLap", plan->start_lap);
    json_key_int(out, "startTyreAge", plan->start_tyre_age);
    json_key(out, "stints");
    json_begin_array(out);
    for (int32_t i = 0; i < plan->stint_count; i++) {
        json_begin_object(out);
        json_key_string(out, "compound", compound_name(plan->stints[i].compound));
        json_key_int(out, "toLap", plan->stints[i].end_lap);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void strategy_editor_to_json(const StrategyEditor *editor, JsonWriter *out)
{
    json_begin_object(out);
    json_key(out, "current");
    write_plan(out, &editor->current);
    json_key(out, "undo");
    json_begin_array(out);
    for (int32_t i = editor->undo.top; i >= 0; i--) {          /* top first */
        write_plan(out, &editor->undo.items[i].plan);
    }
    json_end_array(out);
    json_key(out, "redo");
    json_begin_array(out);
    for (const LinkedStackNode *node = editor->redo.top; node != NULL; node = node->below) {
        write_plan(out, &node->item.plan);
    }
    json_end_array(out);
    json_key_int(out, "undoCapacity", editor->undo.capacity);
    json_key_int(out, "dropped", editor->dropped);
    json_end_object(out);
}
