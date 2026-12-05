#include "pitiq/strategy/strategy_search.h"

#include "pitiq/core/clock.h"
#include "pitiq/core/memory.h"
#include "pitiq/dsa/sort.h"
#include "pitiq/model/tyre_model.h"

#include <stddef.h>
#include <string.h>

StrategyInput strategy_default_input(void)
{
    StrategyInput input;
    memset(&input, 0, sizeof input);
    input.model.base_lap_us = 81000000;
    input.model.abrasiveness_permille = 1000;
    input.model.race_laps = 53;
    input.model.pit_lane_us = 22500000;
    input.choose_start_compound = true;
    input.current_compound = COMPOUND_MEDIUM;
    input.weather = WEATHER_DRY;
    input.pit_loss_us = input.model.pit_lane_us + EXPECTED_STATIONARY_US;
    input.pit_loss_discounted_us = input.pit_loss_us;
    input.discount_until_lap = -1;
    input.max_stops = 2;
    input.lap_step = 2;
    input.min_stint = 5;
    input.top_k = 5;
    input.node_budget = 200000;
    input.use_bound = true;
    input.display_max_nodes = 0;
    return input;
}

/* ---------- helpers on the open stint of a plan ---------- */

static int32_t stint_start_lap(const StrategyPlan *plan, int32_t index)
{
    return index == 0 ? plan->start_lap : plan->stints[index - 1].end_lap;
}

static int32_t stint_start_age(const StrategyPlan *plan, int32_t index)
{
    return index == 0 ? plan->start_tyre_age : 0;
}

/* Predicted time of laps start_lap+1 .. end_lap on one set: O(1) with prefix sums. */
static int64_t stint_time(const StrategySearch *search, Compound compound, int32_t start_lap,
                          int32_t end_lap, int32_t start_age)
{
    const StrategyInput *in = &search->input;
    int64_t laps = end_lap - start_lap;
    int64_t per_lap = in->model.base_lap_us + compound_params(compound)->pace_offset_us
                    + in->driver_offset_us + weather_penalty_us(in->weather, compound);
    int64_t wear = search->wear_prefix[compound][start_age + laps] - search->wear_prefix[compound][start_age];
    int64_t fuel = search->fuel_prefix[end_lap] - search->fuel_prefix[start_lap];
    return laps * per_lap + wear + fuel;
}

static int64_t pit_loss(const StrategyInput *input, int32_t pit_lap)
{
    return pit_lap <= input->discount_until_lap ? input->pit_loss_discounted_us : input->pit_loss_us;
}

/* @lab:begin strategy_lower_bound */
/* Optimistic time for laps from_lap+1 .. finish: fastest compound, no tyre
   wear, no more stops. Real completions can only be slower, so a branch
   whose partial time + this bound cannot beat the K-th best is skipped. */
static int64_t lower_bound(const StrategySearch *search, int32_t from_lap)
{
    const StrategyInput *in = &search->input;
    int64_t best_per_lap = INT64_MAX;
    for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
        int64_t per_lap = compound_params((Compound)c)->pace_offset_us + weather_penalty_us(in->weather, (Compound)c);
        if (per_lap < best_per_lap) {
            best_per_lap = per_lap;
        }
    }
    int64_t laps = in->model.race_laps - from_lap;
    return laps * (in->model.base_lap_us + best_per_lap + in->driver_offset_us)
         + search->fuel_prefix[in->model.race_laps] - search->fuel_prefix[from_lap];
}
/* @lab:end */

static int32_t popcount3(int32_t mask)
{
    return (mask & 1) + ((mask >> 1) & 1) + ((mask >> 2) & 1);
}

static int32_t plan_compound_mask(const StrategyPlan *plan)
{
    int32_t mask = 0;
    for (int32_t i = 0; i < plan->stint_count; i++) {
        mask |= 1 << plan->stints[i].compound;
    }
    return mask;
}

/* Checks a stint of `length` laps ending with tyre age age_end. */
static RejectReason check_stint(const StrategyInput *input, Compound compound, int32_t index,
                                int32_t length, int32_t age_end)
{
    if (age_end > tyre_max_stint(compound)) {
        return REJECT_STINT_TOO_LONG;
    }
    /* The tyres already fitted mid-race may be changed after any number of laps. */
    bool fresh_stint = index > 0 || input->laps_done == 0;
    if (length < (fresh_stint ? input->min_stint : 1)) {
        return REJECT_STINT_TOO_SHORT;
    }
    return REJECT_NONE;
}

static StrategyChoice make_choice(Compound compound, int32_t start_lap, int64_t partial_us, NodeOutcome outcome)
{
    StrategyChoice choice;
    choice.compound = compound;
    choice.stint_start_lap = start_lap;
    choice.stint_end_lap = 0;
    choice.partial_time_us = partial_us;
    choice.bound_time_us = 0;
    choice.outcome = outcome;
    choice.reason = REJECT_NONE;
    return choice;
}

/* Adds a display node if there is room. */
static NaryNode *record(StrategySearch *search, NaryNode *parent, StrategyChoice choice)
{
    if (parent == NULL || search->tree.size >= search->input.display_max_nodes) {
        return NULL;
    }
    return nary_tree_add_child(&search->tree, parent, choice);
}

/* ---------- setup and teardown ---------- */

bool strategy_search_begin(StrategySearch *search, const StrategyInput *input)
{
    memset(search, 0, sizeof *search);
    search->input = *input;
    search->status = SEARCH_FAILED;
    StrategyInput *in = &search->input;
    if (in->top_k < 1) in->top_k = 1;
    if (in->top_k > STRATEGY_MAX_K) in->top_k = STRATEGY_MAX_K;
    if (in->lap_step < 1) in->lap_step = 1;
    if (in->max_stops < 0) in->max_stops = 0;
    if (in->max_stops > MAX_STINTS - 1) in->max_stops = MAX_STINTS - 1;
    if (in->model.race_laps < 1 || in->model.race_laps > STRATEGY_MAX_LAPS || in->laps_done >= in->model.race_laps) {
        return false;
    }
    nary_tree_init(&search->tree);

    /* Prefix sums make every stint time O(1). */
    int32_t total = in->model.race_laps;
    search->max_age = total + in->current_age + 1;
    search->fuel_prefix = pitiq_calloc((size_t)total + 1, sizeof(int64_t));
    for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
        search->wear_prefix[c] = pitiq_calloc((size_t)search->max_age + 1, sizeof(int64_t));
    }
    int32_t children_per_node = COMPOUND_COUNT * (total / in->lap_step + 2);
    bool ok = search->fuel_prefix != NULL && search->wear_prefix[0] != NULL && search->wear_prefix[1] != NULL
           && search->wear_prefix[2] != NULL
           && array_stack_create(&search->stack, (in->max_stops + 2) * children_per_node + 8)
           && binary_heap_create(&search->top, HEAP_MAX, in->top_k, in->top_k);
    if (!ok) {
        strategy_search_end(search);
        return false;
    }
    for (int32_t lap = 1; lap <= total; lap++) {
        search->fuel_prefix[lap] = search->fuel_prefix[lap - 1]
                                 + (int64_t)FUEL_US_PER_KG * fuel_at_lap_g(&in->model, lap) / 1000;
    }
    for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
        for (int32_t age = 1; age <= search->max_age; age++) {
            search->wear_prefix[c][age] = search->wear_prefix[c][age - 1]
                                        + tyre_wear_us((Compound)c, age - 1, in->model.abrasiveness_permille);
        }
    }

    /* Root of the display tree, then the first stint(s) on the stack. */
    NaryNode *root = NULL;
    if (in->display_max_nodes > 0) {
        root = nary_tree_set_root(&search->tree, make_choice(in->current_compound, in->laps_done, 0, OUTCOME_EXPANDED));
    }
    bool choose = in->choose_start_compound && in->laps_done == 0;
    for (int32_t c = COMPOUND_COUNT - 1; c >= 0; c--) {   /* reverse push: soft is explored first */
        if (!choose && c != (int32_t)in->current_compound) {
            continue;
        }
        StackItem frame = stack_item_value(0);
        frame.plan = strategy_plan_empty(in->laps_done, choose ? 0 : in->current_age);
        strategy_plan_add_stint(&frame.plan, (Compound)c, 0);
        frame.partial_time_us = 0;
        frame.depth = 0;
        frame.tree_node = record(search, root, make_choice((Compound)c, in->laps_done, 0, OUTCOME_UNVISITED));
        search->nodes_generated++;
        if (!array_stack_push(&search->stack, frame)) {
            strategy_search_end(search);
            return false;
        }
    }
    search->status = SEARCH_RUNNING;
    return true;
}

void strategy_search_end(StrategySearch *search)
{
    array_stack_destroy(&search->stack);
    binary_heap_destroy(&search->top);
    nary_tree_destroy(&search->tree);
    pitiq_free(search->fuel_prefix);
    search->fuel_prefix = NULL;
    for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
        pitiq_free(search->wear_prefix[c]);
        search->wear_prefix[c] = NULL;
    }
}

/* @lab:begin strategy_offer */
/* Offers a complete strategy to the bounded max-heap of the K best. */
static void offer(StrategySearch *search, const StrategyPlan *plan, int64_t time_us)
{
    HeapItem item;
    item.primary = time_us;
    item.secondary = 0;
    item.tertiary = 0;
    item.sequence = search->leaf_sequence;
    search->leaf_sequence++;

    if (search->top.size < search->input.top_k) {
        item.payload = search->top.size;            /* next free plan slot */
        search->kept_plans[item.payload] = *plan;
        binary_heap_insert(&search->top, item);
        return;
    }
    HeapItem worst;
    binary_heap_peek(&search->top, &worst);         /* O(1): the slowest kept strategy */
    if (time_us < worst.primary) {
        item.payload = worst.payload;               /* reuse the evicted strategy's slot */
        search->kept_plans[item.payload] = *plan;
        binary_heap_replace_root(&search->top, item); /* O(log K) */
    }
}
/* @lab:end */

static void reject(StrategySearch *search, NaryNode *parent, Compound compound, int32_t start_lap,
                   RejectReason reason)
{
    search->rejected[reason]++;
    StrategyChoice choice = make_choice(compound, start_lap, 0, OUTCOME_REJECTED_RULE);
    choice.reason = (int32_t)reason;
    record(search, parent, choice);
}

static void mark_kept(StrategySearch *search);

/* @lab:begin strategy_search_step */
SearchStatus strategy_search_step(StrategySearch *search, int64_t max_nodes)
{
    if (search->status != SEARCH_RUNNING) {
        return search->status;
    }
    if (max_nodes < 1) {
        max_nodes = 1;                                /* always make progress, so a caller's loop ends */
    }
    const StrategyInput *in = &search->input;
    const int32_t total = in->model.race_laps;
    int64_t started = pitiq_clock_ns();
    StackItem frame;

    for (int64_t processed = 0; processed < max_nodes; processed++) {
        if (search->nodes_generated >= in->node_budget) {
            search->status = SEARCH_BUDGET_LIMITED;   /* the rest of the stack is never explored */
            break;
        }
        if (!array_stack_pop(&search->stack, &frame)) {
            search->status = SEARCH_EXHAUSTIVE;       /* nothing left to explore */
            break;
        }
        int32_t index = frame.plan.stint_count - 1;   /* the open (last) stint */
        Compound compound = frame.plan.stints[index].compound;
        int32_t start = stint_start_lap(&frame.plan, index);
        int32_t start_age = stint_start_age(&frame.plan, index);
        NaryNode *node = frame.tree_node;

        /* Branch and bound: skip if even the optimistic finish is too slow. */
        int64_t bound = frame.partial_time_us + lower_bound(search, start);
        if (node != NULL) {
            node->choice.bound_time_us = bound;
        }
        if (in->use_bound && search->top.size == in->top_k) {
            HeapItem worst;
            binary_heap_peek(&search->top, &worst);
            if (bound >= worst.primary) {
                search->rejected[REJECT_BOUND]++;
                if (node != NULL) {
                    node->choice.outcome = OUTCOME_PRUNED_BOUND;
                }
                continue;                             /* backtrack */
            }
        }
        search->nodes_expanded++;
        if (node != NULL) {
            node->choice.outcome = OUTCOME_EXPANDED;
        }

        /* Option A: run this stint to the chequered flag. */
        search->nodes_generated++;
        RejectReason reason = check_stint(in, compound, index, total - start, start_age + total - start);
        if (reason == REJECT_NONE && in->weather == WEATHER_DRY
            && popcount3(in->compounds_used_mask | plan_compound_mask(&frame.plan)) < 2) {
            reason = REJECT_ONE_COMPOUND;
        }
        if (reason != REJECT_NONE) {
            reject(search, node, compound, start, reason);
        } else {
            StrategyPlan complete = frame.plan;
            complete.stints[index].end_lap = total;
            int64_t time = frame.partial_time_us + stint_time(search, compound, start, total, start_age);
            search->strategies_evaluated++;
            StrategyChoice leaf = make_choice(compound, start, time, OUTCOME_COMPLETE);
            leaf.stint_end_lap = total;
            record(search, node, leaf);
            offer(search, &complete, time);
        }

        /* Option B: pit at the end of lap p and fit a new compound. */
        if (frame.depth >= in->max_stops) {
            continue;
        }
        for (int32_t pit_lap = total - 1; pit_lap > start; pit_lap--) {     /* descending push: earliest popped first */
            bool on_grid = pit_lap % in->lap_step == 0;
            bool discounted_now = pit_lap == in->laps_done + 1 && pit_lap <= in->discount_until_lap;
            if (!on_grid && !discounted_now) {
                continue;
            }
            for (int32_t next = COMPOUND_COUNT - 1; next >= 0; next--) {
                search->nodes_generated++;
                RejectReason why = check_stint(in, compound, index, pit_lap - start, start_age + pit_lap - start);
                if (why == REJECT_NONE && total - pit_lap < in->min_stint) {
                    why = REJECT_STINT_TOO_SHORT;    /* no room for a proper final stint */
                }
                if (why != REJECT_NONE) {
                    reject(search, node, (Compound)next, pit_lap, why);
                    continue;
                }
                StackItem child = frame;
                child.plan.stints[index].end_lap = pit_lap;          /* close the current stint */
                strategy_plan_add_stint(&child.plan, (Compound)next, 0); /* open the next one */
                child.partial_time_us = frame.partial_time_us
                                      + stint_time(search, compound, start, pit_lap, start_age)
                                      + pit_loss(in, pit_lap);
                child.depth = frame.depth + 1;
                child.tree_node = record(search, node,
                                         make_choice((Compound)next, pit_lap, child.partial_time_us, OUTCOME_UNVISITED));
                if (!array_stack_push(&search->stack, child)) {
                    search->status = SEARCH_FAILED;
                    search->elapsed_ns += pitiq_clock_ns() - started;
                    return search->status;
                }
            }
        }
        if (array_stack_size(&search->stack) > search->peak_stack) {
            search->peak_stack = array_stack_size(&search->stack);
        }
    }
    search->elapsed_ns += pitiq_clock_ns() - started;
    if (search->status != SEARCH_RUNNING) {
        mark_kept(search);
    }
    return search->status;
}
/* @lab:end */

/* Finds the child of `parent` for this stint, creating it if the display
   limit stopped it being recorded during the search. */
static NaryNode *path_child(StrategySearch *search, NaryNode *parent, Compound compound,
                            int32_t start_lap, int32_t end_lap, int64_t partial_us)
{
    for (NaryNode *child = parent->first_child; child != NULL; child = child->next_sibling) {
        if (child->choice.compound == compound && child->choice.stint_start_lap == start_lap
            && child->choice.stint_end_lap == end_lap && child->choice.outcome != OUTCOME_REJECTED_RULE) {
            return child;
        }
    }
    StrategyChoice choice = make_choice(compound, start_lap, partial_us, end_lap > 0 ? OUTCOME_COMPLETE : OUTCOME_EXPANDED);
    choice.stint_end_lap = end_lap;
    return nary_tree_add_child(&search->tree, parent, choice);
}

/* When the search stops, make sure the path to every kept strategy is in
   the display tree and mark the kept leaves (and the best one). */
static void mark_kept(StrategySearch *search)
{
    if (search->tree.root == NULL) {
        return;
    }
    int64_t best_time = INT64_MAX;
    NaryNode *best_leaf = NULL;
    for (int32_t i = 0; i < search->top.size; i++) {
        const StrategyPlan *plan = &search->kept_plans[search->top.items[i].payload];
        NaryNode *node = search->tree.root;
        int64_t partial = 0;
        for (int32_t s = 0; s < plan->stint_count && node != NULL; s++) {
            int32_t start = stint_start_lap(plan, s);
            node = path_child(search, node, plan->stints[s].compound, start, 0, partial);
            partial += stint_time(search, plan->stints[s].compound, start, plan->stints[s].end_lap, stint_start_age(plan, s));
            if (s + 1 < plan->stint_count) {
                partial += pit_loss(&search->input, plan->stints[s].end_lap);
            }
        }
        if (node == NULL) {
            continue;                                 /* out of memory: leave the tree as it is */
        }
        int32_t last = plan->stint_count - 1;
        NaryNode *leaf = path_child(search, node, plan->stints[last].compound, stint_start_lap(plan, last),
                                    search->input.model.race_laps, search->top.items[i].primary);
        if (leaf == NULL) {
            continue;
        }
        leaf->choice.outcome = OUTCOME_TOP_K;
        if (search->top.items[i].primary < best_time) {
            best_time = search->top.items[i].primary;
            best_leaf = leaf;
        }
    }
    if (best_leaf != NULL) {
        best_leaf->choice.outcome = OUTCOME_BEST;
    }
}

SearchStatus strategy_search_run(StrategySearch *search)
{
    while (strategy_search_step(search, 100000) == SEARCH_RUNNING) {
    }
    return search->status;
}

int32_t strategy_search_results(StrategySearch *search, RankedStrategy *out, int32_t capacity)
{
    SortItem order[STRATEGY_MAX_K];
    int32_t count = search->top.size;
    for (int32_t i = 0; i < count; i++) {
        order[i].key = search->top.items[i].primary;
        /* heap_sort breaks ties by id: use the discovery number, so two plans
           with the same predicted time are listed in the order they were found
           (not in whatever heap slot they happen to occupy). */
        order[i].id = (int32_t)search->top.items[i].sequence;
    }
    heap_sort(order, count, NULL, NULL);              /* fastest first */
    int32_t written = 0;
    for (int32_t i = 0; i < count && written < capacity; i++) {
        int32_t slot = 0;                             /* find the kept plan with that discovery number */
        while (slot < count && (int32_t)search->top.items[slot].sequence != order[i].id) {
            slot++;
        }
        out[written].plan = search->kept_plans[search->top.items[slot].payload];
        out[written].predicted_us = order[i].key;
        written++;
    }
    return written;
}

/* ---------- evaluation of a single plan (used for baselines and checks) ---------- */

int64_t strategy_evaluate_plan(const StrategyInput *input, const StrategyPlan *plan, RejectReason *reason)
{
    StrategySearch scratch;
    StrategyInput copy = *input;
    copy.display_max_nodes = 0;
    copy.top_k = 1;
    RejectReason why = REJECT_NONE;
    int64_t total_time = -1;
    if (plan->stint_count < 1 || !strategy_search_begin(&scratch, &copy)) {
        if (reason != NULL) {
            *reason = REJECT_STINT_TOO_SHORT;
        }
        return -1;
    }
    /* The laps must be in range before anything is looked up by lap: every
       stint ends after it starts, and no stint ends past the finish (the fuel
       prefix array has race_laps + 1 entries). Plans can come from the user. */
    if (plan->start_lap != input->laps_done || plan->stint_count > MAX_STINTS) {
        why = REJECT_STINT_TOO_SHORT;
    }
    for (int32_t i = 0; i < plan->stint_count && why == REJECT_NONE; i++) {
        if (plan->stints[i].end_lap <= stint_start_lap(plan, i) || plan->stints[i].end_lap > input->model.race_laps) {
            why = REJECT_STINT_TOO_SHORT;
        }
    }
    int64_t time = 0;
    for (int32_t i = 0; i < plan->stint_count && why == REJECT_NONE; i++) {
        int32_t start = stint_start_lap(plan, i);
        int32_t end = plan->stints[i].end_lap;
        int32_t age = stint_start_age(plan, i);
        why = check_stint(input, plan->stints[i].compound, i, end - start, age + end - start);
        if (why == REJECT_NONE) {
            time += stint_time(&scratch, plan->stints[i].compound, start, end, age);
            if (i + 1 < plan->stint_count) {
                time += pit_loss(input, end);
            }
        }
    }
    if (why == REJECT_NONE && plan->stints[plan->stint_count - 1].end_lap != input->model.race_laps) {
        why = REJECT_STINT_TOO_SHORT;
    }
    if (why == REJECT_NONE && input->weather == WEATHER_DRY
        && popcount3(input->compounds_used_mask | plan_compound_mask(plan)) < 2) {
        why = REJECT_ONE_COMPOUND;
    }
    if (why == REJECT_NONE) {
        total_time = time;
    }
    strategy_search_end(&scratch);
    if (reason != NULL) {
        *reason = why;
    }
    return total_time;
}

/* The baseline the search is compared against: a fixed rule, no search.
   Use the fewest stops that give a legal plan (judged by
   strategy_evaluate_plan, the same rules the search uses): the remaining laps
   are shared equally, fresh stints are never shorter than the minimum stint
   (the tyres fitted now take what is left), and compounds alternate medium
   and hard after the tyres fitted now. From the start at
   Monza that is one stop at half distance; at Monaco (78 laps, 39 laps on
   mediums is past the tyre's limit) it is two stops; with a few laps left it
   is often no stop at all. If no equal split is legal, the one-stop split is
   returned and evaluating it reports why (callers show "no legal fixed plan").
   At most MAX_STINTS evaluations, each O(race laps). */
StrategyPlan strategy_fixed_baseline(const StrategyInput *input)
{
    int32_t remaining = input->model.race_laps - input->laps_done;
    int32_t first_age = input->laps_done == 0 ? 0 : input->current_age;
    Compound first = input->laps_done == 0 ? COMPOUND_MEDIUM : input->current_compound;
    StrategyPlan fallback = strategy_plan_empty(input->laps_done, first_age);
    for (int32_t stops = 0; stops < MAX_STINTS; stops++) {
        if (remaining < stops + 1) {
            break;                                /* not enough laps for that many stints */
        }
        /* Fresh stints get an equal share, but never less than the minimum
           stint; the tyres fitted now run whatever is left first. */
        int32_t fresh = stops == 0 ? 0 : remaining / (stops + 1);
        if (stops > 0 && fresh < input->min_stint) {
            fresh = input->min_stint;
        }
        int32_t first_length = remaining - stops * fresh;
        if (first_length < 1) {
            break;                                /* more stops cannot fit either */
        }
        StrategyPlan plan = strategy_plan_empty(input->laps_done, first_age);
        Compound compound = first;
        int32_t end = input->laps_done + first_length;
        strategy_plan_add_stint(&plan, compound, end);
        for (int32_t s = 1; s <= stops; s++) {
            compound = compound == COMPOUND_HARD ? COMPOUND_MEDIUM : COMPOUND_HARD;
            end += fresh;
            strategy_plan_add_stint(&plan, compound, end);
        }
        if (stops == 1) {
            fallback = plan;
        }
        if (strategy_evaluate_plan(input, &plan, NULL) >= 0) {
            return plan;
        }
    }
    return fallback;
}

/* ---------- reporting ---------- */

const char *search_status_name(SearchStatus status)
{
    switch (status) {
    case SEARCH_RUNNING:        return "running";
    case SEARCH_EXHAUSTIVE:     return "exhaustive_within_constraints";
    case SEARCH_BUDGET_LIMITED: return "budget_limited_best_found";
    default:                    return "failed";
    }
}

const char *reject_reason_name(RejectReason reason)
{
    switch (reason) {
    case REJECT_STINT_TOO_LONG:  return "stint_too_long";
    case REJECT_STINT_TOO_SHORT: return "stint_too_short";
    case REJECT_ONE_COMPOUND:    return "single_compound";
    case REJECT_BOUND:           return "bound";
    default:                     return "none";
    }
}

static void write_plan(JsonWriter *out, const StrategyPlan *plan)
{
    json_key_int(out, "startLap", plan->start_lap);
    json_key(out, "stints");
    json_begin_array(out);
    for (int32_t i = 0; i < plan->stint_count; i++) {
        json_begin_object(out);
        json_key_string(out, "compound", compound_name(plan->stints[i].compound));
        json_key_int(out, "fromLap", stint_start_lap(plan, i));
        json_key_int(out, "toLap", plan->stints[i].end_lap);
        json_end_object(out);
    }
    json_end_array(out);
}

void strategy_search_to_json(StrategySearch *search, JsonWriter *out, bool include_tree)
{
    RankedStrategy ranked[STRATEGY_MAX_K];
    int32_t count = strategy_search_results(search, ranked, STRATEGY_MAX_K);
    const StrategyInput *in = &search->input;
    json_begin_object(out);
    json_key_string(out, "status", search_status_name(search->status));
    json_key_int(out, "nodesGenerated", search->nodes_generated);
    json_key_int(out, "nodesExpanded", search->nodes_expanded);
    json_key_int(out, "strategiesEvaluated", search->strategies_evaluated);
    json_key_int(out, "nodeBudget", in->node_budget);
    json_key_int(out, "elapsedNs", search->elapsed_ns);
    json_key_int(out, "peakStack", search->peak_stack);
    json_key_int(out, "heapComparisons", search->top.counters.comparisons);
    json_key(out, "rejected");
    json_begin_object(out);
    int64_t rejected_total = 0;
    for (int32_t r = 1; r < REJECT_REASON_COUNT; r++) {
        json_key_int(out, reject_reason_name((RejectReason)r), search->rejected[r]);
        rejected_total += search->rejected[r];
    }
    json_key_int(out, "total", rejected_total);
    json_end_object(out);
    json_key(out, "constraints");
    json_begin_object(out);
    json_key_int(out, "laps", in->model.race_laps);
    json_key_int(out, "lapsDone", in->laps_done);
    json_key_int(out, "maxStops", in->max_stops);
    json_key_int(out, "lapStep", in->lap_step);
    json_key_int(out, "minStint", in->min_stint);
    json_key_int(out, "topK", in->top_k);
    json_key_bool(out, "twoCompoundRule", in->weather == WEATHER_DRY);
    json_key_string(out, "weather", weather_name(in->weather));
    json_key_int(out, "pitLossUs", in->pit_loss_us);
    json_key_int(out, "pitLossDiscountedUs", in->pit_loss_discounted_us);
    json_key_int(out, "discountUntilLap", in->discount_until_lap);
    json_end_object(out);
    json_key(out, "strategies");
    json_begin_array(out);
    for (int32_t i = 0; i < count; i++) {
        json_begin_object(out);
        json_key_int(out, "rank", i + 1);
        json_key_int(out, "predictedUs", ranked[i].predicted_us);
        json_key_int(out, "stops", strategy_plan_stop_count(&ranked[i].plan));
        write_plan(out, &ranked[i].plan);
        json_end_object(out);
    }
    json_end_array(out);
    StrategyPlan baseline = strategy_fixed_baseline(in);
    int64_t baseline_time = strategy_evaluate_plan(in, &baseline, NULL);
    json_key(out, "baseline");
    json_begin_object(out);
    json_key_string(out, "name", "fixed rule: fewest equal stints");
    json_key_int(out, "predictedUs", baseline_time);
    write_plan(out, &baseline);
    json_end_object(out);
    if (include_tree) {
        /* Mark the kept strategies in the display tree. */
        json_key(out, "tree");
        nary_tree_to_json(&search->tree, out, search->tree.size);
    }
    json_end_object(out);
}
