/*
 * traversal.h — the four classic tree traversals.
 *
 *   pre-order   : node, then left subtree, then right subtree
 *   in-order    : left subtree, node, right subtree  (BST/AVL: sorted order)
 *   post-order  : left subtree, right subtree, node   (used to free trees)
 *   level-order : row by row from the root, using a QUEUE
 *
 * Each function writes the ids of the visited nodes, in visiting order,
 * into `out_ids` (at most `capacity` of them) and returns how many it
 * wrote. The DSA Laboratory animates exactly this order. The first three
 * are recursive; level-order uses the SimpleQueue from simple_queue.h.
 * All are O(n) time; recursion uses O(h) stack. Level-order allocates a
 * SimpleQueue of capacity n (a simple queue cannot reuse slots), so O(n) space.
 */
#ifndef PITIQ_DSA_TRAVERSAL_H
#define PITIQ_DSA_TRAVERSAL_H

#include "pitiq/core/counters.h"
#include "pitiq/dsa/avl.h"
#include "pitiq/dsa/bst.h"
#include "pitiq/dsa/nary_tree.h"

#include <stdint.h>

typedef enum TraversalOrder {
    TRAVERSAL_PREORDER = 0,
    TRAVERSAL_INORDER = 1,
    TRAVERSAL_POSTORDER = 2,
    TRAVERSAL_LEVELORDER = 3
} TraversalOrder;

int32_t bst_traverse(const Bst *tree, TraversalOrder order, int32_t *out_ids, int32_t capacity, OpCounters *counters);
int32_t avl_traverse(const Avl *tree, TraversalOrder order, int32_t *out_ids, int32_t capacity, OpCounters *counters);
/* N-ary trees have no "in-order"; INORDER is treated as pre-order. Returns -1 if out of memory. */
int32_t nary_traverse(const NaryTree *tree, TraversalOrder order, int32_t *out_ids, int32_t capacity, OpCounters *counters);
const char *traversal_order_name(TraversalOrder order);

#endif
