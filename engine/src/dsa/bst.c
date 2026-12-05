#include "pitiq/dsa/bst.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

void bst_init(Bst *tree)
{
    tree->root = NULL;
    tree->size = 0;
    tree->next_id = 0;
    counters_reset(&tree->counters);
    tree->trace = NULL;
}

void bst_destroy(Bst *tree)
{
    /* Iterative so that a degenerate (list-shaped) tree cannot overflow the
       call stack: rotate left children up until the root has none, then
       free the root and continue with its right child. */
    BstNode *node = tree->root;
    while (node != NULL) {
        if (node->left != NULL) {
            BstNode *left = node->left;
            node->left = left->right;
            left->right = node;
            node = left;
        } else {
            BstNode *right = node->right;
            pitiq_free(node);
            tree->counters.frees++;
            node = right;
        }
    }
    tree->root = NULL;
    tree->size = 0;
}

/* Compares and counts one comparison. */
static int compare(Bst *tree, const LapRecord *a, const LapRecord *b)
{
    tree->counters.comparisons++;
    return lap_record_compare(a, b);
}

/* @lab:begin bst_insert */
bool bst_insert(Bst *tree, LapRecord record)
{
    BstNode *parent = NULL;
    BstNode *current = tree->root;
    int direction = 0;
    while (current != NULL) {                /* walk down to an empty spot */
        tree->counters.node_visits++;
        direction = compare(tree, &record, &current->record);
        trace_step(tree->trace, __FILE__, __LINE__, direction < 0 ? "Faster: go left" : "Slower: go right", current->id, -1);
        if (direction == 0) {
            return false;                    /* already in the tree */
        }
        parent = current;
        current = direction < 0 ? current->left : current->right;
    }
    BstNode *node = pitiq_malloc(sizeof *node);
    if (node == NULL) {
        return false;
    }
    tree->counters.allocations++;
    node->id = tree->next_id;
    tree->next_id++;
    node->record = record;
    node->left = NULL;
    node->right = NULL;

    if (parent == NULL) {
        tree->root = node;                   /* first node becomes the root */
    } else if (direction < 0) {
        parent->left = node;
    } else {
        parent->right = node;
    }
    tree->counters.pointer_writes++;
    tree->size++;
    trace_step(tree->trace, __FILE__, __LINE__, "Attach the new node as a leaf", node->id, parent == NULL ? -1 : parent->id);
    return true;
}
/* @lab:end */

/* @lab:begin bst_search */
BstNode *bst_search(Bst *tree, const LapRecord *key)
{
    BstNode *current = tree->root;
    while (current != NULL) {
        tree->counters.node_visits++;
        int direction = compare(tree, key, &current->record);
        trace_step(tree->trace, __FILE__, __LINE__, "Compare the key with this node", current->id, -1);
        if (direction == 0) {
            return current;                  /* found */
        }
        current = direction < 0 ? current->left : current->right;
    }
    return NULL;                             /* fell off the tree: not present */
}
/* @lab:end */

/* @lab:begin bst_delete */
bool bst_delete(Bst *tree, const LapRecord *key)
{
    BstNode *parent = NULL;
    BstNode *node = tree->root;
    while (node != NULL) {                   /* 1. find the node and its parent */
        tree->counters.node_visits++;
        int direction = compare(tree, key, &node->record);
        if (direction == 0) {
            break;
        }
        parent = node;
        node = direction < 0 ? node->left : node->right;
    }
    if (node == NULL) {
        return false;
    }
    trace_step(tree->trace, __FILE__, __LINE__, "Found the node to delete", node->id, -1);

    if (node->left != NULL && node->right != NULL) {
        /* 2. Two children: copy in the in-order successor (smallest node of
              the right subtree), then delete the successor instead. */
        BstNode *successor_parent = node;
        BstNode *successor = node->right;
        while (successor->left != NULL) {
            successor_parent = successor;
            successor = successor->left;
            tree->counters.node_visits++;
        }
        trace_step(tree->trace, __FILE__, __LINE__, "Two children: use the in-order successor", node->id, successor->id);
        node->record = successor->record;
        tree->counters.element_moves++;
        parent = successor_parent;
        node = successor;                    /* successor has no left child */
    }

    /* 3. Now node has at most one child: link that child to the parent. */
    BstNode *child = node->left != NULL ? node->left : node->right;
    if (parent == NULL) {
        tree->root = child;
    } else if (parent->left == node) {
        parent->left = child;
    } else {
        parent->right = child;
    }
    tree->counters.pointer_writes++;
    trace_step(tree->trace, __FILE__, __LINE__, "Parent adopts the only child (or NULL)", parent == NULL ? -1 : parent->id,
               child == NULL ? -1 : child->id);
    pitiq_free(node);
    tree->counters.frees++;
    tree->size--;
    return true;
}
/* @lab:end */

BstNode *bst_minimum(Bst *tree)
{
    BstNode *node = tree->root;
    while (node != NULL && node->left != NULL) {
        tree->counters.node_visits++;
        node = node->left;
    }
    return node;
}

static int32_t count_below(Bst *tree, const BstNode *node, int64_t threshold_us)
{
    if (node == NULL) {
        return 0;
    }
    tree->counters.node_visits++;
    tree->counters.comparisons++;
    if (node->record.lap_time_us >= threshold_us) {
        return count_below(tree, node->left, threshold_us);   /* right side is all too slow */
    }
    return 1 + count_below(tree, node->left, threshold_us) + count_below(tree, node->right, threshold_us);
}

int32_t bst_count_below(Bst *tree, int64_t threshold_us)
{
    return count_below(tree, tree->root, threshold_us);
}

int32_t bst_height(const BstNode *node)
{
    if (node == NULL) {
        return 0;
    }
    int32_t left = bst_height(node->left);
    int32_t right = bst_height(node->right);
    return (left > right ? left : right) + 1;
}

static bool check_range(const BstNode *node, const LapRecord *low, const LapRecord *high, int32_t *count)
{
    if (node == NULL) {
        return true;
    }
    (*count)++;
    if (low != NULL && lap_record_compare(&node->record, low) <= 0) {
        return false;
    }
    if (high != NULL && lap_record_compare(&node->record, high) >= 0) {
        return false;
    }
    return check_range(node->left, low, &node->record, count) && check_range(node->right, &node->record, high, count);
}

bool bst_check(const Bst *tree)
{
    int32_t count = 0;
    return check_range(tree->root, NULL, NULL, &count) && count == tree->size;
}

static void write_node(const BstNode *node, int32_t parent, JsonWriter *out, int32_t *remaining)
{
    if (node == NULL || *remaining <= 0) {
        return;
    }
    (*remaining)--;
    json_begin_object(out);
    json_key_int(out, "id", node->id);
    json_key_int(out, "parent", parent);
    json_key_int(out, "left", node->left == NULL ? -1 : node->left->id);
    json_key_int(out, "right", node->right == NULL ? -1 : node->right->id);
    json_key_int(out, "lapUs", node->record.lap_time_us);
    json_key_int(out, "driverId", node->record.driver_id);
    json_key_int(out, "lap", node->record.lap);
    json_end_object(out);
    write_node(node->left, node->id, out, remaining);
    write_node(node->right, node->id, out, remaining);
}

void bst_to_json(const Bst *tree, JsonWriter *out, int32_t max_nodes)
{
    int32_t remaining = max_nodes;
    json_begin_object(out);
    json_key_string(out, "kind", "bst");
    json_key_int(out, "size", tree->size);
    json_key_int(out, "height", bst_height(tree->root));
    json_key_int(out, "root", tree->root == NULL ? -1 : tree->root->id);
    json_key(out, "nodes");
    json_begin_array(out);
    write_node(tree->root, -1, out, &remaining);
    json_end_array(out);
    json_end_object(out);
}

void bst_snapshot(const void *tree, JsonWriter *out)
{
    bst_to_json((const Bst *)tree, out, 256);
}
