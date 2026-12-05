/*
 * strategy_search.h — pit-strategy optimiser (Units II, IV and V together).
 *
 * WHAT IT SEARCHES
 *   An N-ary decision tree. Each node is "a stint that starts at lap s on
 *   compound c". Its children are the choices for the next stop: pit at the
 *   end of lap p (on a grid of lap_step laps) and fit compound c'. A node can
 *   also be completed by running its stint to the chequered flag.
 *
 * HOW
 *   - Depth-first, using an explicit ARRAY STACK (Unit II). Popping a node
 *     and pushing its children is backtracking: when a branch is finished or
 *     abandoned, the next item on the stack is the most recent alternative.
 *   - Rules reject impossible stints (too long for the tyre, too short, only
 *     one dry compound used).
 *   - BRANCH AND BOUND: each node has an optimistic estimate (lower bound) of
 *     the best race time any of its completions could reach. If that is not
 *     better than the K-th best complete strategy found so far, the whole
 *     branch is skipped.
 *   - The K best complete strategies are kept in a BOUNDED MAX-HEAP
 *     (Unit V): the slowest kept strategy is at the root, so "is this new
 *     strategy good enough?" is one comparison with the root, O(1), and
 *     replacing it is O(log K).
 *   - Explored nodes (up to a display limit) are recorded in an N-ARY TREE
 *     (Unit IV) for the Strategy Lab.
 *
 * WHAT A RESULT MEANS
 *   - SEARCH_EXHAUSTIVE: every node within the constraints was either
 *     evaluated or provably dominated, so the top K are the best K on the
 *     explored grid and model. Not a claim about strategies outside it.
 *   - SEARCH_BUDGET_LIMITED: the node budget ran out first; the result is the
 *     best found, and better strategies may exist on the grid.
 *
 * The search can run in batches (strategy_search_step) so a user interface
 * stays responsive.
 */
#ifndef PITIQ_STRATEGY_STRATEGY_SEARCH_H
#define PITIQ_STRATEGY_STRATEGY_SEARCH_H

#include "pitiq/adt/strategy_plan.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/dsa/array_stack.h"
#include "pitiq/dsa/binary_heap.h"
#include "pitiq/dsa/nary_tree.h"
#include "pitiq/model/lap_time_model.h"

#include <stdbool.h>
#include <stdint.h>

#define STRATEGY_MAX_K 10
#define STRATEGY_MAX_LAPS 100

typedef enum RejectReason {
    REJECT_NONE = 0,
    REJECT_STINT_TOO_LONG = 1,     /* tyre would be past its cliff + 6 laps */
    REJECT_STINT_TOO_SHORT = 2,    /* fewer laps than the minimum stint */
    REJECT_ONE_COMPOUND = 3,       /* dry race finished on a single compound */
    REJECT_BOUND = 4,              /* cannot beat the K-th best (branch and bound) */
    REJECT_REASON_COUNT = 5
} RejectReason;

typedef enum SearchStatus {
    SEARCH_RUNNING = 0,
    SEARCH_EXHAUSTIVE = 1,
    SEARCH_BUDGET_LIMITED = 2,
    SEARCH_FAILED = 3              /* out of memory or stack overflow */
} SearchStatus;

typedef struct StrategyInput {
    LapModel model;
    int32_t  laps_done;              /* laps completed now (0 before the start) */
    bool     choose_start_compound;  /* only meaningful when laps_done == 0 */
    Compound current_compound;
    int32_t  current_age;            /* laps on the current set */
    int32_t  compounds_used_mask;    /* compounds already used in this race */
    int64_t  driver_offset_us;
    Weather  weather;
    int64_t  pit_loss_us;            /* green-flag pit lane + expected stationary */
    int64_t  pit_loss_discounted_us; /* same under a safety car / VSC */
    int32_t  discount_until_lap;     /* stops at the end of laps <= this get the discount */
    int32_t  max_stops;              /* 1..4 */
    int32_t  lap_step;               /* pit-lap grid spacing, >= 1 */
    int32_t  min_stint;              /* minimum laps on a new set */
    int32_t  top_k;                  /* 1..STRATEGY_MAX_K */
    int64_t  node_budget;            /* stop after generating this many nodes */
    bool     use_bound;              /* false only for validation runs */
    int32_t  display_max_nodes;      /* nodes recorded in the display tree (0 = none) */
} StrategyInput;

typedef struct RankedStrategy {
    StrategyPlan plan;
    int64_t      predicted_us;       /* predicted time for the remaining laps */
} RankedStrategy;

typedef struct StrategySearch {
    StrategyInput input;
    SearchStatus  status;
    ArrayStack    stack;             /* DFS frontier */
    BinaryHeap    top;               /* MAX heap, capacity K */
    StrategyPlan  kept_plans[STRATEGY_MAX_K];
    NaryTree      tree;              /* explored nodes for display */
    int64_t      *wear_prefix[COMPOUND_COUNT]; /* wear_prefix[c][n] = sum of wear for ages 0..n-1 */
    int64_t      *fuel_prefix;       /* fuel_prefix[l] = sum of fuel effect for laps 1..l */
    int32_t       max_age;
    int64_t       nodes_generated;
    int64_t       nodes_expanded;
    int64_t       strategies_evaluated;
    int64_t       rejected[REJECT_REASON_COUNT];
    int64_t       elapsed_ns;
    int32_t       peak_stack;
    uint32_t      leaf_sequence;
} StrategySearch;

StrategyInput strategy_default_input(void);
bool          strategy_search_begin(StrategySearch *search, const StrategyInput *input);
SearchStatus  strategy_search_step(StrategySearch *search, int64_t max_nodes);  /* run up to max_nodes */
SearchStatus  strategy_search_run(StrategySearch *search);                      /* run to completion */
int32_t       strategy_search_results(StrategySearch *search, RankedStrategy *out, int32_t capacity); /* best first */
void          strategy_search_end(StrategySearch *search);                      /* frees everything */
void          strategy_search_to_json(StrategySearch *search, JsonWriter *out, bool include_tree);
const char   *search_status_name(SearchStatus status);
const char   *reject_reason_name(RejectReason reason);

/* Predicted time of one complete plan under the same model, O(stints).
   Returns -1 if the plan breaks a rule (reason written if not NULL). */
int64_t strategy_evaluate_plan(const StrategyInput *input, const StrategyPlan *plan, RejectReason *reason);

/* The fixed baseline (no search): the fewest equal stints every tyre can legally
   run, medium then hard alternating. One stop at half distance where that fits. */
StrategyPlan strategy_fixed_baseline(const StrategyInput *input);

#endif
