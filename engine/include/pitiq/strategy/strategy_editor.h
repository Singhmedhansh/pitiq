/*
 * strategy_editor.h — UNDO and REDO for the Strategy Lab, with two stacks.
 *
 *   undo: ARRAY STACK of earlier plans     redo: LINKED STACK of undone plans
 *
 *   apply(new):  push current onto undo, clear redo, current = new
 *   undo():      push current onto redo, current = pop(undo)
 *   redo():      push current onto undo, current = pop(redo)
 *
 * Every step is O(1) (clearing redo is O(k) for k undone plans).
 * Ownership: the editor owns both stacks.
 */
#ifndef PITIQ_STRATEGY_STRATEGY_EDITOR_H
#define PITIQ_STRATEGY_STRATEGY_EDITOR_H

#include "pitiq/adt/strategy_plan.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/dsa/array_stack.h"
#include "pitiq/dsa/linked_stack.h"

#include <stdbool.h>

#define UNDO_CAPACITY 64

typedef struct StrategyEditor {
    StrategyPlan current;
    ArrayStack   undo;
    LinkedStack  redo;
    int32_t      dropped;   /* edits forgotten because the undo stack was full */
} StrategyEditor;

bool strategy_editor_create(StrategyEditor *editor, StrategyPlan initial);
void strategy_editor_destroy(StrategyEditor *editor);
bool strategy_editor_apply(StrategyEditor *editor, StrategyPlan plan);
bool strategy_editor_undo(StrategyEditor *editor);   /* false if nothing to undo */
bool strategy_editor_redo(StrategyEditor *editor);   /* false if nothing to redo */
void strategy_editor_to_json(const StrategyEditor *editor, JsonWriter *out);

#endif
