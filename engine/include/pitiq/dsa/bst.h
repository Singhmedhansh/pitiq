/*
 * bst.h — BINARY SEARCH TREE of lap records, ordered by lap time.
 *
 * For every node: all laps in its left subtree are faster, all laps in its
 * right subtree are slower. Search, insert and delete follow one path from
 * the root, so they cost O(h), where h is the height of the tree.
 *
 * Use in PitIQ: an index of every lap of the race, answering "fastest lap"
 * (leftmost node) and "how many laps were under X seconds". Because lap
 * times often get steadily faster as fuel burns off, laps can arrive in
 * nearly sorted order — exactly the case that makes a plain BST degenerate
 * into a list (h = n). The AVL tree (avl.h) fixes this; the Performance
 * page measures the difference.
 *
 * Ownership: the tree owns its nodes; LapRecords are copied in.
 */
#ifndef PITIQ_DSA_BST_H
#define PITIQ_DSA_BST_H

#include "pitiq/adt/lap_record.h"
#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct BstNode {
    int32_t         id;
    LapRecord       record;
    struct BstNode *left;
    struct BstNode *right;
} BstNode;

typedef struct Bst {
    BstNode   *root;
    int32_t    size;
    int32_t    next_id;
    OpCounters counters;
    Trace     *trace;
} Bst;

void     bst_init(Bst *tree);
void     bst_destroy(Bst *tree);                             /* O(n), iterative */
bool     bst_insert(Bst *tree, LapRecord record);            /* O(h); false if duplicate or out of memory */
BstNode *bst_search(Bst *tree, const LapRecord *key);        /* O(h) */
bool     bst_delete(Bst *tree, const LapRecord *key);        /* O(h); handles 0, 1 and 2 children */
BstNode *bst_minimum(Bst *tree);                             /* O(h): fastest lap */
int32_t  bst_count_below(Bst *tree, int64_t threshold_us);   /* O(h + answer) range query */
int32_t  bst_height(const BstNode *node);                    /* O(n) */
bool     bst_check(const Bst *tree);                         /* ordering and size hold */
void     bst_to_json(const Bst *tree, JsonWriter *out, int32_t max_nodes);
void     bst_snapshot(const void *tree, JsonWriter *out);

#endif
