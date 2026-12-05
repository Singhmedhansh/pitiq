#include "pitiq/dsa/avl.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

void avl_init(Avl *tree)
{
    tree->root = NULL;
    tree->size = 0;
    tree->next_id = 0;
    tree->rotations_ll = 0;
    tree->rotations_rr = 0;
    tree->rotations_lr = 0;
    tree->rotations_rl = 0;
    counters_reset(&tree->counters);
    tree->trace = NULL;
    tree->pending_rotation = NULL;
    tree->pending_a = -1;
    tree->pending_b = -1;
}

static void free_nodes(Avl *tree, AvlNode *node)
{
    if (node == NULL) {
        return;
    }
    free_nodes(tree, node->left);            /* post-order: children first */
    free_nodes(tree, node->right);
    pitiq_free(node);
    tree->counters.frees++;
}

void avl_destroy(Avl *tree)
{
    free_nodes(tree, tree->root);
    tree->root = NULL;
    tree->size = 0;
}

int32_t avl_height(const AvlNode *node)
{
    return node == NULL ? 0 : node->height;
}

static int32_t larger(int32_t a, int32_t b) { return a > b ? a : b; }

static void update_height(AvlNode *node)
{
    node->height = larger(avl_height(node->left), avl_height(node->right)) + 1;
}

static int32_t balance_factor(const AvlNode *node)
{
    return avl_height(node->left) - avl_height(node->right);
}

/* @lab:begin avl_rotations */
/*        y                x
 *       / \              / \
 *      x   C    --->    A   y
 *     / \                  / \
 *    A   B                B   C        rotate_right(y)          */
static AvlNode *rotate_right(Avl *tree, AvlNode *y)
{
    AvlNode *x = y->left;
    AvlNode *b = x->right;
    x->right = y;                            /* y becomes x's right child */
    y->left = b;                             /* B moves across to y */
    update_height(y);                        /* y is lower now: update it first */
    update_height(x);
    tree->counters.pointer_writes += 2;
    tree->counters.rotations++;
    tree->pending_rotation = "Rotate right: the left child rises";
    tree->pending_a = x->id;
    tree->pending_b = y->id;
    return x;                                /* x is the new root of this subtree */
}

static AvlNode *rotate_left(Avl *tree, AvlNode *x)
{
    AvlNode *y = x->right;
    AvlNode *b = y->left;
    y->left = x;                             /* mirror image of rotate_right */
    x->right = b;
    update_height(x);
    update_height(y);
    tree->counters.pointer_writes += 2;
    tree->counters.rotations++;
    tree->pending_rotation = "Rotate left: the right child rises";
    tree->pending_a = y->id;
    tree->pending_b = x->id;
    return y;
}

/* Records the rotation in the trace now that the tree is whole again. */
static void trace_pending_rotation(Avl *tree, int line)
{
    if (tree->pending_rotation != NULL) {
        trace_step(tree->trace, __FILE__, line, tree->pending_rotation, tree->pending_a, tree->pending_b);
        tree->pending_rotation = NULL;
    }
}

/* Restores the AVL property at one node and returns the subtree's new root. */
static AvlNode *rebalance(Avl *tree, AvlNode *node)
{
    update_height(node);
    int32_t balance = balance_factor(node);
    if (balance > 1) {                       /* left side too tall */
        if (balance_factor(node->left) < 0) {
            tree->rotations_lr++;            /* LR case */
            node->left = rotate_left(tree, node->left);
        } else {
            tree->rotations_ll++;            /* LL case */
        }
        return rotate_right(tree, node);
    }
    if (balance < -1) {                      /* right side too tall */
        if (balance_factor(node->right) > 0) {
            tree->rotations_rl++;            /* RL case */
            node->right = rotate_right(tree, node->right);
        } else {
            tree->rotations_rr++;            /* RR case */
        }
        return rotate_left(tree, node);
    }
    return node;                             /* already balanced */
}
/* @lab:end */

/* @lab:begin avl_insert */
static AvlNode *insert_at(Avl *tree, AvlNode *node, const LapRecord *record, bool *inserted)
{
    if (node == NULL) {                      /* empty spot found: new leaf */
        AvlNode *leaf = pitiq_malloc(sizeof *leaf);
        if (leaf == NULL) {
            return NULL;
        }
        tree->counters.allocations++;
        leaf->id = tree->next_id;
        tree->next_id++;
        leaf->record = *record;
        leaf->height = 1;
        leaf->left = NULL;
        leaf->right = NULL;
        *inserted = true;
        return leaf;                         /* the caller links it in */
    }
    tree->counters.node_visits++;
    tree->counters.comparisons++;
    int direction = lap_record_compare(record, &node->record);
    trace_step(tree->trace, __FILE__, __LINE__, direction < 0 ? "Faster: go left" : "Slower: go right", node->id, -1);
    if (direction == 0) {
        return node;                         /* duplicate: nothing to do */
    }
    if (direction < 0) {
        AvlNode *new_left = insert_at(tree, node->left, record, inserted);
        if (new_left == NULL) {
            return node;                     /* allocation failed below: tree unchanged */
        }
        node->left = new_left;
        if (new_left->id == tree->next_id - 1 && new_left->height == 1 && *inserted) {
            trace_step(tree->trace, __FILE__, __LINE__, "Link the new leaf as the left child", new_left->id, node->id);
        }
        trace_pending_rotation(tree, __LINE__);
    } else {
        AvlNode *new_right = insert_at(tree, node->right, record, inserted);
        if (new_right == NULL) {
            return node;
        }
        node->right = new_right;
        if (new_right->id == tree->next_id - 1 && new_right->height == 1 && *inserted) {
            trace_step(tree->trace, __FILE__, __LINE__, "Link the new leaf as the right child", new_right->id, node->id);
        }
        trace_pending_rotation(tree, __LINE__);
    }
    return rebalance(tree, node);            /* fix balance on the way back up */
}

bool avl_insert(Avl *tree, LapRecord record)
{
    bool inserted = false;
    AvlNode *new_root = insert_at(tree, tree->root, &record, &inserted);
    if (new_root != NULL) {
        tree->root = new_root;
        trace_pending_rotation(tree, __LINE__);
    }
    if (inserted) {
        tree->size++;
    }
    return inserted;
}
/* @lab:end */

AvlNode *avl_search(Avl *tree, const LapRecord *key)
{
    AvlNode *current = tree->root;
    while (current != NULL) {
        tree->counters.node_visits++;
        tree->counters.comparisons++;
        int direction = lap_record_compare(key, &current->record);
        trace_step(tree->trace, __FILE__, __LINE__, "Compare the key with this node", current->id, -1);
        if (direction == 0) {
            return current;
        }
        current = direction < 0 ? current->left : current->right;
    }
    return NULL;
}

/* @lab:begin avl_delete */
static AvlNode *delete_at(Avl *tree, AvlNode *node, const LapRecord *key, bool *deleted)
{
    if (node == NULL) {
        return NULL;                         /* not found */
    }
    tree->counters.node_visits++;
    tree->counters.comparisons++;
    int direction = lap_record_compare(key, &node->record);
    if (direction < 0) {
        node->left = delete_at(tree, node->left, key, deleted);
        trace_pending_rotation(tree, __LINE__);
    } else if (direction > 0) {
        node->right = delete_at(tree, node->right, key, deleted);
        trace_pending_rotation(tree, __LINE__);
    } else {
        *deleted = true;
        trace_step(tree->trace, __FILE__, __LINE__, "Found the node to delete", node->id, -1);
        if (node->left == NULL || node->right == NULL) {
            AvlNode *child = node->left != NULL ? node->left : node->right;
            pitiq_free(node);                /* 0 or 1 child: the child takes its place */
            tree->counters.frees++;
            return child;
        }
        AvlNode *successor = node->right;    /* 2 children: copy the in-order successor */
        while (successor->left != NULL) {
            successor = successor->left;
        }
        LapRecord successor_key = successor->record;
        node->record = successor_key;
        tree->counters.element_moves++;
        bool removed = false;
        node->right = delete_at(tree, node->right, &successor_key, &removed);
        trace_pending_rotation(tree, __LINE__);
    }
    return rebalance(tree, node);
}

bool avl_delete(Avl *tree, const LapRecord *key)
{
    bool deleted = false;
    tree->root = delete_at(tree, tree->root, key, &deleted);
    trace_pending_rotation(tree, __LINE__);
    if (deleted) {
        tree->size--;
    }
    return deleted;
}
/* @lab:end */

AvlNode *avl_minimum(Avl *tree)
{
    AvlNode *node = tree->root;
    while (node != NULL && node->left != NULL) {
        tree->counters.node_visits++;
        node = node->left;
    }
    return node;
}

static bool check_node(const AvlNode *node, const LapRecord *low, const LapRecord *high, int32_t *count)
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
    int32_t expected = larger(avl_height(node->left), avl_height(node->right)) + 1;
    int32_t balance = balance_factor(node);
    if (node->height != expected || balance < -1 || balance > 1) {
        return false;
    }
    return check_node(node->left, low, &node->record, count) && check_node(node->right, &node->record, high, count);
}

bool avl_check(const Avl *tree)
{
    int32_t count = 0;
    return check_node(tree->root, NULL, NULL, &count) && count == tree->size;
}

static void write_node(const AvlNode *node, int32_t parent, JsonWriter *out, int32_t *remaining)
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
    json_key_int(out, "height", node->height);
    json_key_int(out, "balance", balance_factor(node));
    json_key_int(out, "lapUs", node->record.lap_time_us);
    json_key_int(out, "driverId", node->record.driver_id);
    json_key_int(out, "lap", node->record.lap);
    json_end_object(out);
    write_node(node->left, node->id, out, remaining);
    write_node(node->right, node->id, out, remaining);
}

void avl_to_json(const Avl *tree, JsonWriter *out, int32_t max_nodes)
{
    int32_t remaining = max_nodes;
    json_begin_object(out);
    json_key_string(out, "kind", "avl");
    json_key_int(out, "size", tree->size);
    json_key_int(out, "height", avl_height(tree->root));
    json_key_int(out, "root", tree->root == NULL ? -1 : tree->root->id);
    json_key(out, "rotations");
    json_begin_object(out);
    json_key_int(out, "ll", tree->rotations_ll);
    json_key_int(out, "rr", tree->rotations_rr);
    json_key_int(out, "lr", tree->rotations_lr);
    json_key_int(out, "rl", tree->rotations_rl);
    json_end_object(out);
    json_key(out, "nodes");
    json_begin_array(out);
    write_node(tree->root, -1, out, &remaining);
    json_end_array(out);
    json_end_object(out);
}

void avl_snapshot(const void *tree, JsonWriter *out)
{
    avl_to_json((const Avl *)tree, out, 256);
}
