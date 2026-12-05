#include "pitiq/dsa/items.h"

#include <stddef.h>

StackItem stack_item_value(int32_t value)
{
    StackItem item;
    item.value = value;
    item.parent = -1;
    item.plan = strategy_plan_empty(0, 0);
    item.partial_time_us = 0;
    item.depth = 0;
    item.tree_node = NULL;
    return item;
}

QueueItem queue_item_value(int32_t value, int64_t time_us)
{
    QueueItem item;
    item.value = value;
    item.time_us = time_us;
    item.nary_node = NULL;
    item.bst_node = NULL;
    item.avl_node = NULL;
    return item;
}
