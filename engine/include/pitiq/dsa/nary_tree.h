/*
 * nary_tree.h — N-ARY TREE (first-child / next-sibling form): the strategy tree.
 *
 * A node may have any number of children. Instead of an array of child
 * pointers, each node points to its FIRST child and to its NEXT SIBLING:
 *
 *   root
 *    |
 *   [M pit 20] -> [M pit 22] -> [H pit 22] -> ...      (siblings)
 *    |
 *   [H to end] -> [S pit 40] -> ...                    (children of M pit 20)
 *
 * Use in PitIQ: each level is one more pit-stop decision (which lap, which
 * tyre). The strategy search records the nodes it explores here, with the
 * outcome of each (accepted, pruned by the bound, broke a rule), so the
 * Strategy Lab can draw the tree it actually searched.
 *
 * Ownership: the tree owns every node; nary_tree_destroy frees them
 * post-order (children before parents).
 */
#ifndef PITIQ_DSA_NARY_TREE_H
#define PITIQ_DSA_NARY_TREE_H

#include "pitiq/adt/tyre.h"
#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum NodeOutcome {
    OUTCOME_EXPANDED = 0,      /* inner node whose children were explored */
    OUTCOME_COMPLETE = 1,      /* full strategy evaluated */
    OUTCOME_PRUNED_BOUND = 2,  /* cannot beat the K-th best: skipped */
    OUTCOME_REJECTED_RULE = 3, /* breaks a strategy rule */
    OUTCOME_UNVISITED = 4,     /* search stopped before reaching it */
    OUTCOME_TOP_K = 5,         /* complete and among the K best at the end */
    OUTCOME_BEST = 6           /* the recommended strategy */
} NodeOutcome;

typedef struct StrategyChoice {
    Compound compound;         /* tyre fitted for the stint that starts here */
    int32_t  stint_start_lap;  /* laps completed when the stint starts (pit lap) */
    int32_t  stint_end_lap;    /* set on complete strategies: race end */
    int64_t  partial_time_us;  /* predicted time of all laps decided so far */
    int64_t  bound_time_us;    /* partial + optimistic estimate of the rest */
    NodeOutcome outcome;
    int32_t  reason;           /* rule broken, when outcome is REJECTED_RULE */
} StrategyChoice;

typedef struct NaryNode {
    int32_t          id;
    int32_t          depth;
    StrategyChoice   choice;
    struct NaryNode *parent;
    struct NaryNode *first_child;
    struct NaryNode *next_sibling;
    struct NaryNode *last_child;   /* lets add_child append in O(1) */
    int32_t          child_count;
} NaryNode;

typedef struct NaryTree {
    NaryNode  *root;
    int32_t    size;
    int32_t    next_id;
    OpCounters counters;
    Trace     *trace;
} NaryTree;

void      nary_tree_init(NaryTree *tree);
void      nary_tree_destroy(NaryTree *tree);                                 /* O(n) post-order */
NaryNode *nary_tree_set_root(NaryTree *tree, StrategyChoice choice);         /* O(1) (frees any old tree) */
NaryNode *nary_tree_add_child(NaryTree *tree, NaryNode *parent, StrategyChoice choice); /* O(1) */
NaryNode *nary_tree_find(NaryTree *tree, int32_t id);                        /* O(n) pre-order search */
bool      nary_tree_delete_subtree(NaryTree *tree, NaryNode *node);          /* O(size of subtree) */
int32_t   nary_tree_height(const NaryNode *node);                            /* O(n) */
bool      nary_tree_check(const NaryTree *tree);
void      nary_tree_to_json(const NaryTree *tree, JsonWriter *out, int32_t max_nodes);
void      nary_tree_snapshot(const void *tree, JsonWriter *out);
const char *node_outcome_name(NodeOutcome outcome);

#endif
