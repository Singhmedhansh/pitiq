#include "pitiq/dsa/nary_tree.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

void nary_tree_init(NaryTree *tree)
{
    tree->root = NULL;
    tree->size = 0;
    tree->next_id = 0;
    counters_reset(&tree->counters);
    tree->trace = NULL;
}

/* Frees a node and everything below it: children first (post-order). */
static int32_t free_subtree(NaryTree *tree, NaryNode *node)
{
    int32_t freed = 0;
    NaryNode *child = node->first_child;
    while (child != NULL) {
        NaryNode *next = child->next_sibling;
        freed += free_subtree(tree, child);
        child = next;
    }
    pitiq_free(node);
    tree->counters.frees++;
    return freed + 1;
}

void nary_tree_destroy(NaryTree *tree)
{
    if (tree->root != NULL) {
        free_subtree(tree, tree->root);
    }
    tree->root = NULL;
    tree->size = 0;
}

static NaryNode *new_node(NaryTree *tree, StrategyChoice choice)
{
    NaryNode *node = pitiq_malloc(sizeof *node);
    if (node == NULL) {
        return NULL;
    }
    tree->counters.allocations++;
    node->id = tree->next_id;
    tree->next_id++;
    node->depth = 0;
    node->choice = choice;
    node->parent = NULL;
    node->first_child = NULL;
    node->next_sibling = NULL;
    node->last_child = NULL;
    node->child_count = 0;
    return node;
}

NaryNode *nary_tree_set_root(NaryTree *tree, StrategyChoice choice)
{
    nary_tree_destroy(tree);
    tree->next_id = 0;
    NaryNode *node = new_node(tree, choice);
    if (node == NULL) {
        return NULL;
    }
    tree->root = node;
    tree->size = 1;
    return node;
}

/* @lab:begin nary_tree_add_child */
NaryNode *nary_tree_add_child(NaryTree *tree, NaryNode *parent, StrategyChoice choice)
{
    NaryNode *child = new_node(tree, choice);
    if (child == NULL) {
        return NULL;
    }
    child->parent = parent;
    child->depth = parent->depth + 1;
    if (parent->first_child == NULL) {
        parent->first_child = child;         /* first child of this parent */
    } else {
        parent->last_child->next_sibling = child; /* join the end of the sibling chain */
    }
    parent->last_child = child;
    parent->child_count++;
    tree->counters.pointer_writes += 3;
    tree->size++;
    trace_step(tree->trace, __FILE__, __LINE__, "Attach the new choice as the parent's last child", parent->id, child->id);
    return child;
}
/* @lab:end */

/* @lab:begin nary_tree_find */
static NaryNode *find_in(NaryTree *tree, NaryNode *node, int32_t id)
{
    if (node == NULL) {
        return NULL;
    }
    tree->counters.node_visits++;
    tree->counters.comparisons++;
    if (node->id == id) {
        return node;                         /* visit the node itself first (pre-order) */
    }
    for (NaryNode *child = node->first_child; child != NULL; child = child->next_sibling) {
        NaryNode *found = find_in(tree, child, id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}
/* @lab:end */

NaryNode *nary_tree_find(NaryTree *tree, int32_t id)
{
    return find_in(tree, tree->root, id);
}

bool nary_tree_delete_subtree(NaryTree *tree, NaryNode *node)
{
    if (node == NULL) {
        return false;
    }
    if (node == tree->root) {
        nary_tree_destroy(tree);
        return true;
    }
    NaryNode *parent = node->parent;
    /* Unlink node from its parent's sibling chain. */
    NaryNode *previous = NULL;
    NaryNode *current = parent->first_child;
    while (current != NULL && current != node) {
        previous = current;
        current = current->next_sibling;
    }
    if (current == NULL) {
        return false;                        /* not actually a child: tree is inconsistent */
    }
    if (previous == NULL) {
        parent->first_child = node->next_sibling;
    } else {
        previous->next_sibling = node->next_sibling;
    }
    if (parent->last_child == node) {
        parent->last_child = previous;
    }
    parent->child_count--;
    tree->size -= free_subtree(tree, node);
    return true;
}

int32_t nary_tree_height(const NaryNode *node)
{
    if (node == NULL) {
        return 0;
    }
    int32_t tallest = 0;
    for (const NaryNode *child = node->first_child; child != NULL; child = child->next_sibling) {
        int32_t height = nary_tree_height(child);
        if (height > tallest) {
            tallest = height;
        }
    }
    return tallest + 1;
}

static bool check_node(const NaryNode *node, int32_t *count)
{
    (*count)++;
    int32_t children = 0;
    const NaryNode *last = NULL;
    for (const NaryNode *child = node->first_child; child != NULL; child = child->next_sibling) {
        if (child->parent != node || child->depth != node->depth + 1) {
            return false;
        }
        if (!check_node(child, count)) {
            return false;
        }
        children++;
        last = child;
    }
    return children == node->child_count && last == node->last_child;
}

bool nary_tree_check(const NaryTree *tree)
{
    if (tree->root == NULL) {
        return tree->size == 0;
    }
    int32_t count = 0;
    return tree->root->parent == NULL && check_node(tree->root, &count) && count == tree->size;
}

const char *node_outcome_name(NodeOutcome outcome)
{
    switch (outcome) {
    case OUTCOME_EXPANDED:      return "expanded";
    case OUTCOME_COMPLETE:      return "complete";
    case OUTCOME_PRUNED_BOUND:  return "pruned";
    case OUTCOME_REJECTED_RULE: return "rejected";
    case OUTCOME_UNVISITED:     return "unvisited";
    case OUTCOME_TOP_K:         return "top_k";
    case OUTCOME_BEST:          return "best";
    default:                    return "unknown";
    }
}

/* Writes nodes in pre-order as a flat list with parent ids. */
static void write_node(const NaryNode *node, JsonWriter *out, int32_t *remaining)
{
    if (*remaining <= 0) {
        return;
    }
    (*remaining)--;
    json_begin_object(out);
    json_key_int(out, "id", node->id);
    json_key_int(out, "parent", node->parent == NULL ? -1 : node->parent->id);
    json_key_int(out, "depth", node->depth);
    json_key_int(out, "children", node->child_count);
    json_key_string(out, "compound", compound_name(node->choice.compound));
    json_key_int(out, "startLap", node->choice.stint_start_lap);
    json_key_int(out, "endLap", node->choice.stint_end_lap);
    json_key_int(out, "partialUs", node->choice.partial_time_us);
    json_key_int(out, "boundUs", node->choice.bound_time_us);
    json_key_string(out, "outcome", node_outcome_name(node->choice.outcome));
    json_key_int(out, "reason", node->choice.reason);
    json_end_object(out);
    for (const NaryNode *child = node->first_child; child != NULL; child = child->next_sibling) {
        write_node(child, out, remaining);
    }
}

void nary_tree_to_json(const NaryTree *tree, JsonWriter *out, int32_t max_nodes)
{
    int32_t remaining = max_nodes;
    json_begin_object(out);
    json_key_string(out, "kind", "nary_tree");
    json_key_int(out, "size", tree->size);
    json_key_int(out, "height", nary_tree_height(tree->root));
    json_key(out, "nodes");
    json_begin_array(out);
    if (tree->root != NULL) {
        write_node(tree->root, out, &remaining);
    }
    json_end_array(out);
    json_key_bool(out, "truncated", remaining <= 0 && tree->size > max_nodes);
    json_end_object(out);
}

void nary_tree_snapshot(const void *tree, JsonWriter *out)
{
    nary_tree_to_json((const NaryTree *)tree, out, 400);
}
