/*
 * avl.h — AVL TREE: a self-balancing binary search tree of lap records.
 *
 * Same ordering rule as the BST, plus one more: at every node the heights
 * of the left and right subtrees differ by at most 1 (balance factor -1, 0
 * or +1). After each insert or delete, nodes on the path back to the root
 * are re-balanced with rotations:
 *
 *   LL case -> rotate right     RR case -> rotate left
 *   LR case -> rotate left, then right     RL case -> rotate right, then left
 *
 * This keeps the height below about 1.44 log2(n), so search, insert and
 * delete are O(log n) even when laps arrive in sorted order.
 *
 * Use in PitIQ: the balanced lap-time index. Ownership: owns its nodes.
 */
#ifndef PITIQ_DSA_AVL_H
#define PITIQ_DSA_AVL_H

#include "pitiq/adt/lap_record.h"
#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct AvlNode {
    int32_t         id;
    LapRecord       record;
    int32_t         height;  /* leaf = 1 */
    struct AvlNode *left;
    struct AvlNode *right;
} AvlNode;

typedef struct Avl {
    AvlNode   *root;
    int32_t    size;
    int32_t    next_id;
    int32_t    rotations_ll;
    int32_t    rotations_rr;
    int32_t    rotations_lr;
    int32_t    rotations_rl;
    OpCounters counters;
    Trace     *trace;
    const char *pending_rotation;  /* set by a rotation, traced once the subtree is re-attached */
    int32_t     pending_a;
    int32_t     pending_b;
} Avl;

void     avl_init(Avl *tree);
void     avl_destroy(Avl *tree);                          /* O(n) */
bool     avl_insert(Avl *tree, LapRecord record);         /* O(log n); false if duplicate / out of memory */
AvlNode *avl_search(Avl *tree, const LapRecord *key);     /* O(log n) */
bool     avl_delete(Avl *tree, const LapRecord *key);     /* O(log n) */
AvlNode *avl_minimum(Avl *tree);                          /* O(log n) */
int32_t  avl_height(const AvlNode *node);                 /* O(1): stored */
bool     avl_check(const Avl *tree);                      /* ordering, stored heights, balance */
void     avl_to_json(const Avl *tree, JsonWriter *out, int32_t max_nodes);
void     avl_snapshot(const void *tree, JsonWriter *out);

#endif
