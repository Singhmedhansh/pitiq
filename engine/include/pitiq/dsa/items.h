/*
 * items.h — the element types stored in PitIQ's stacks and queues.
 *
 * C has no templates, so instead of a generic "void *" container each stack
 * and queue stores one concrete struct. A user fills in only the fields it
 * needs; the comments say who uses what.
 */
#ifndef PITIQ_DSA_ITEMS_H
#define PITIQ_DSA_ITEMS_H

#include "pitiq/adt/strategy_plan.h"

#include <stdint.h>

struct NaryNode;
struct BstNode;
struct AvlNode;

/* Stored in ArrayStack and LinkedStack. */
typedef struct StackItem {
    int32_t          value;            /* graph DFS: vertex id */
    int32_t          parent;           /* graph DFS: vertex we came from, -1 at the start */
    StrategyPlan     plan;             /* undo/redo and strategy search: the plan so far */
    int64_t          partial_time_us;  /* strategy search: predicted time of the decided laps */
    int32_t          depth;            /* strategy search: number of stops decided */
    struct NaryNode *tree_node;        /* strategy search: node in the display tree, or NULL */
} StackItem;

/* Stored in SimpleQueue and CircularQueue. */
typedef struct QueueItem {
    int32_t          value;            /* BFS: vertex id; outbox: car id; benchmark: sequence */
    int64_t          time_us;          /* telemetry: sector time; outbox: event time */
    struct NaryNode *nary_node;        /* level-order traversal of the strategy tree */
    struct BstNode  *bst_node;         /* level-order traversal of a BST */
    struct AvlNode  *avl_node;         /* level-order traversal of an AVL tree */
} QueueItem;

StackItem stack_item_value(int32_t value);
QueueItem queue_item_value(int32_t value, int64_t time_us);

#endif
