/* STR tests: strategy search validity, branch-and-bound vs exhaustive, budgets, batches. */
#include "unity.h"
#include <stdio.h>
#include "test_support.h"

#include "pitiq/model/tyre_model.h"
#include "pitiq/sim/circuit.h"
#include "pitiq/strategy/strategy_search.h"

#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static StrategyInput small_input(int32_t laps, int32_t stops, int32_t step)
{
    StrategyInput in = strategy_default_input();
    in.model.race_laps = laps;
    in.model.base_lap_us = 80000000;
    in.max_stops = stops;
    in.lap_step = step;
    in.min_stint = 3;
    in.top_k = 5;
    in.node_budget = 50000000;
    in.pit_loss_us = 5000000;          /* cheap stops so multi-stop plans compete */
    in.pit_loss_discounted_us = 5000000;
    return in;
}

static int64_t direct_sum(const StrategyInput *in, const StrategyPlan *plan)
{
    int64_t time = 0;
    for (int32_t i = 0; i < plan->stint_count; i++) {
        int32_t start = i == 0 ? plan->start_lap : plan->stints[i - 1].end_lap;
        int32_t age = i == 0 ? plan->start_tyre_age : 0;
        for (int32_t lap = start + 1; lap <= plan->stints[i].end_lap; lap++) {
            time += lap_time_us(&in->model, plan->stints[i].compound, age + (lap - start - 1), lap,
                                in->driver_offset_us, in->weather);
        }
        if (i + 1 < plan->stint_count) {
            time += plan->stints[i].end_lap <= in->discount_until_lap ? in->pit_loss_discounted_us : in->pit_loss_us;
        }
    }
    return time;
}

static void test_prefix_sum_evaluation_equals_lap_by_lap_sum(void)
{
    StrategyInput in = small_input(53, 2, 1);
    in.model.abrasiveness_permille = 1150;
    in.driver_offset_us = -123456;
    StrategyPlan plan = strategy_plan_empty(0, 0);
    strategy_plan_add_stint(&plan, COMPOUND_SOFT, 15);
    strategy_plan_add_stint(&plan, COMPOUND_MEDIUM, 40);
    strategy_plan_add_stint(&plan, COMPOUND_HARD, 53);
    RejectReason why;
    TEST_ASSERT_EQUAL_INT64(direct_sum(&in, &plan), strategy_evaluate_plan(&in, &plan, &why));
    TEST_ASSERT_EQUAL_INT(REJECT_NONE, why);
    StrategyPlan one = strategy_plan_empty(0, 0);
    strategy_plan_add_stint(&one, COMPOUND_HARD, 53);
    TEST_ASSERT_EQUAL_INT64(-1, strategy_evaluate_plan(&in, &one, &why));
    TEST_ASSERT_EQUAL_INT(REJECT_STINT_TOO_LONG, why);     /* 53 laps > hard cliff + 6 */
}

/* ---- independent brute force: enumerate every plan on the grid recursively ---- */
typedef struct Best { int64_t times[8]; int32_t count; int32_t k; } Best;

static void keep(Best *best, int64_t t)
{
    int32_t i = best->count < best->k ? best->count : best->k - 1;
    if (best->count == best->k && t >= best->times[best->k - 1]) {
        return;
    }
    while (i > 0 && best->times[i - 1] > t) {
        best->times[i] = best->times[i - 1];
        i--;
    }
    best->times[i] = t;
    if (best->count < best->k) {
        best->count++;
    }
}

static void enumerate(const StrategyInput *in, StrategyPlan *plan, Best *best)
{
    int32_t index = plan->stint_count - 1;
    int32_t start = index == 0 ? plan->start_lap : plan->stints[index - 1].end_lap;
    plan->stints[index].end_lap = in->model.race_laps;
    int64_t t = strategy_evaluate_plan(in, plan, NULL);
    if (t >= 0) {
        keep(best, t);
    }
    if (index >= in->max_stops) {
        return;
    }
    for (int32_t p = start + 1; p < in->model.race_laps; p++) {
        if (p % in->lap_step != 0) {
            continue;
        }
        for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
            StrategyPlan child = *plan;
            child.stints[index].end_lap = p;
            strategy_plan_add_stint(&child, (Compound)c, 0);
            enumerate(in, &child, best);
        }
    }
}

static void brute_force(const StrategyInput *in, Best *best)
{
    best->count = 0;
    best->k = in->top_k;
    for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
        StrategyPlan plan = strategy_plan_empty(0, 0);
        strategy_plan_add_stint(&plan, (Compound)c, 0);
        enumerate(in, &plan, best);
    }
}

static int32_t run(const StrategyInput *in, RankedStrategy *out, StrategySearch *search_out, bool keep_search)
{
    StrategySearch search;
    TEST_ASSERT_TRUE(strategy_search_begin(&search, in));
    strategy_search_run(&search);
    int32_t n = strategy_search_results(&search, out, STRATEGY_MAX_K);
    if (keep_search) {
        *search_out = search;
    } else {
        strategy_search_end(&search);
    }
    return n;
}

static void test_str1_every_result_obeys_rules_and_matches_evaluation(void)
{
    StrategyInput in = small_input(53, 3, 2);
    in.pit_loss_us = 24000000;
    RankedStrategy out[STRATEGY_MAX_K];
    int32_t n = run(&in, out, NULL, false);
    TEST_ASSERT_EQUAL_INT32(5, n);
    for (int32_t i = 0; i < n; i++) {
        RejectReason why;
        TEST_ASSERT_EQUAL_INT64(out[i].predicted_us, strategy_evaluate_plan(&in, &out[i].plan, &why));
        TEST_ASSERT_EQUAL_INT(REJECT_NONE, why);
        TEST_ASSERT_EQUAL_INT64(direct_sum(&in, &out[i].plan), out[i].predicted_us);
        if (i > 0) {
            TEST_ASSERT_TRUE(out[i - 1].predicted_us <= out[i].predicted_us);
        }
    }
}

static void test_str2_small_races_match_independent_brute_force(void)
{
    for (int32_t laps = 8; laps <= 15; laps++) {
        for (int32_t stops = 1; stops <= 3; stops++) {
            StrategyInput in = small_input(laps, stops, 1);
            Best best;
            brute_force(&in, &best);
            RankedStrategy pruned[STRATEGY_MAX_K];
            int32_t n = run(&in, pruned, NULL, false);
            TEST_ASSERT_EQUAL_INT32(best.count, n);
            for (int32_t i = 0; i < n; i++) {
                TEST_ASSERT_EQUAL_INT64(best.times[i], pruned[i].predicted_us);
            }
        }
    }
}

static void test_str3_bound_keeps_top_k_and_generates_fewer_nodes(void)
{
    StrategyInput in = small_input(53, 2, 2);
    in.pit_loss_us = 23000000;
    StrategySearch pruned_search, full_search;
    RankedStrategy pruned[STRATEGY_MAX_K], full[STRATEGY_MAX_K];
    int32_t n1 = run(&in, pruned, &pruned_search, true);
    in.use_bound = false;
    int32_t n2 = run(&in, full, &full_search, true);
    TEST_ASSERT_EQUAL_INT32(n2, n1);
    for (int32_t i = 0; i < n1; i++) {
        TEST_ASSERT_EQUAL_INT64(full[i].predicted_us, pruned[i].predicted_us);
        TEST_ASSERT_TRUE(strategy_plan_equal(&full[i].plan, &pruned[i].plan));
    }
    TEST_ASSERT_TRUE(pruned_search.nodes_generated < full_search.nodes_generated);
    TEST_ASSERT_TRUE(pruned_search.rejected[REJECT_BOUND] > 0);
    TEST_ASSERT_EQUAL_INT64(0, full_search.rejected[REJECT_BOUND]);
    TEST_ASSERT_EQUAL_INT(SEARCH_EXHAUSTIVE, pruned_search.status);
    strategy_search_end(&pruned_search);
    strategy_search_end(&full_search);
}

static void test_str4_budget_limit_is_respected_and_labelled(void)
{
    StrategyInput in = small_input(53, 3, 1);
    in.node_budget = 5000;
    StrategySearch search;
    TEST_ASSERT_TRUE(strategy_search_begin(&search, &in));
    TEST_ASSERT_EQUAL_INT(SEARCH_BUDGET_LIMITED, strategy_search_run(&search));
    TEST_ASSERT_TRUE(search.nodes_generated >= 5000);
    TEST_ASSERT_TRUE(search.nodes_generated < 5000 + 600);   /* at most one expansion over */
    TEST_ASSERT_EQUAL_STRING("budget_limited_best_found", search_status_name(search.status));
    strategy_search_end(&search);
    in.node_budget = 50000000;
    TEST_ASSERT_TRUE(strategy_search_begin(&search, &in));
    TEST_ASSERT_EQUAL_INT(SEARCH_EXHAUSTIVE, strategy_search_run(&search));
    strategy_search_end(&search);
}

static void test_str5_node_accounting_adds_up(void)
{
    const int64_t budgets[] = {50000000, 3000};
    for (int b = 0; b < 2; b++) {
        StrategyInput in = small_input(40, 3, 2);
        in.node_budget = budgets[b];
        StrategySearch search;
        TEST_ASSERT_TRUE(strategy_search_begin(&search, &in));
        strategy_search_run(&search);
        int64_t rule_rejections = search.rejected[REJECT_STINT_TOO_LONG] + search.rejected[REJECT_STINT_TOO_SHORT]
                                + search.rejected[REJECT_ONE_COMPOUND];
        int64_t accounted = search.strategies_evaluated + rule_rejections + search.nodes_expanded
                          + search.rejected[REJECT_BOUND] + array_stack_size(&search.stack);
        TEST_ASSERT_EQUAL_INT64(search.nodes_generated, accounted);
        strategy_search_end(&search);
    }
}

static void test_str6_batched_search_equals_single_run(void)
{
    StrategyInput in = small_input(53, 2, 2);
    RankedStrategy reference[STRATEGY_MAX_K];
    int32_t n = run(&in, reference, NULL, false);
    const int64_t batches[] = {1, 7, 1000};
    for (int b = 0; b < 3; b++) {
        StrategySearch search;
        TEST_ASSERT_TRUE(strategy_search_begin(&search, &in));
        while (strategy_search_step(&search, batches[b]) == SEARCH_RUNNING) {
        }
        RankedStrategy out[STRATEGY_MAX_K];
        TEST_ASSERT_EQUAL_INT32(n, strategy_search_results(&search, out, STRATEGY_MAX_K));
        for (int32_t i = 0; i < n; i++) {
            TEST_ASSERT_EQUAL_INT64(reference[i].predicted_us, out[i].predicted_us);
        }
        strategy_search_end(&search);
    }
}

static void test_safety_car_discount_makes_an_immediate_stop_attractive(void)
{
    StrategyInput in = small_input(53, 1, 2);
    in.pit_loss_us = 24000000;
    in.laps_done = 20;
    in.choose_start_compound = false;
    in.current_compound = COMPOUND_MEDIUM;
    in.current_age = 20;
    in.compounds_used_mask = 1 << COMPOUND_MEDIUM;
    in.pit_loss_discounted_us = 12000000;
    in.discount_until_lap = 21;                    /* SC out: stopping at the end of lap 21 is cheap */
    RankedStrategy out[STRATEGY_MAX_K];
    TEST_ASSERT_TRUE(run(&in, out, NULL, false) > 0);
    TEST_ASSERT_EQUAL_INT32(21, out[0].plan.stints[0].end_lap);
    TEST_ASSERT_EQUAL_INT(COMPOUND_HARD, out[0].plan.stints[1].compound);
}

static void test_display_tree_and_json(void)
{
    StrategyInput in = small_input(30, 2, 3);
    in.display_max_nodes = 300;
    StrategySearch search;
    TEST_ASSERT_TRUE(strategy_search_begin(&search, &in));
    strategy_search_run(&search);
    TEST_ASSERT_TRUE(nary_tree_check(&search.tree));
    /* explored nodes up to the limit, plus the paths to the K kept strategies */
    TEST_ASSERT_TRUE(search.tree.size > 10 && search.tree.size <= 300 + 5 * (2 + 2));
    JsonWriter w;
    json_init(&w);
    strategy_search_to_json(&search, &w, true);
    TEST_ASSERT_FALSE(w.failed);
    TEST_ASSERT_NOT_NULL(strstr(w.text, "\"status\":\"exhaustive_within_constraints\""));
    TEST_ASSERT_NOT_NULL(strstr(w.text, "\"outcome\":\"best\""));
    json_destroy(&w);
    strategy_search_end(&search);
}

static void test_invalid_inputs_are_refused(void)
{
    StrategySearch search;
    StrategyInput in = small_input(53, 2, 2);
    in.laps_done = 53;
    TEST_ASSERT_FALSE(strategy_search_begin(&search, &in));
    in = small_input(0, 2, 2);
    TEST_ASSERT_FALSE(strategy_search_begin(&search, &in));
}

/* Regression: the fixed baseline was "one stop at half distance", which is an
   illegal plan at Monaco (78 laps: a 39-lap medium stint is past its limit),
   so the baseline evaluated to -1 and the benchmark reported a nonsense gain.
   The baseline must be a legal plan on every circuit, also mid-race. */
static void test_fixed_baseline_is_legal_on_every_circuit(void)
{
    for (int32_t id = 0; id < CIRCUIT_COUNT; id++) {
        const CircuitSpec *spec = circuit_spec(id);
        for (int32_t done = 0; done < spec->default_laps - 12; done += 7) {
            StrategyInput input = strategy_default_input();
            input.model.base_lap_us = spec->base_lap_us;
            input.model.abrasiveness_permille = spec->abrasiveness_permille;
            input.model.race_laps = spec->default_laps;
            input.model.pit_lane_us = spec->pit_lane_us;
            input.laps_done = done;
            input.current_compound = COMPOUND_MEDIUM;
            input.current_age = done == 0 ? 0 : (done % 10);
            input.compounds_used_mask = done == 0 ? 0 : (1u << COMPOUND_MEDIUM);
            StrategyPlan plan = strategy_fixed_baseline(&input);
            RejectReason why = REJECT_NONE;
            int64_t time = strategy_evaluate_plan(&input, &plan, &why);
            TEST_ASSERT_EQUAL_INT_MESSAGE(REJECT_NONE, why, spec->key);
            TEST_ASSERT_TRUE_MESSAGE(time > 0, spec->key);
            TEST_ASSERT_EQUAL_INT(spec->default_laps, plan.stints[plan.stint_count - 1].end_lap);
        }
    }
    /* Where one stop fits, the baseline is one stop at (about) half distance:
       53 laps -> the fresh hards run 26, the starting mediums 27. */
    StrategyInput monza = strategy_default_input();
    monza.model.race_laps = 53;
    StrategyPlan one = strategy_fixed_baseline(&monza);
    TEST_ASSERT_EQUAL_INT(2, one.stint_count);
    TEST_ASSERT_EQUAL_INT(27, one.stints[0].end_lap);
}

/* Review (simulation) finding 3: mid-race and near the finish the baseline was
   often illegal although legal plans existed. Now, on every real circuit, from
   every lap and current tyre, the baseline is legal whenever the search can
   find any legal plan at all. */
static void test_fixed_baseline_legal_whenever_a_legal_plan_exists(void)
{
    for (int32_t id = 0; id < CIRCUIT_COUNT; id++) {
        const CircuitSpec *spec = circuit_spec(id);
        for (int32_t done = 1; done < spec->default_laps; done += 2) {
            for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
                StrategyInput input = strategy_default_input();
                input.model.base_lap_us = spec->base_lap_us;
                input.model.abrasiveness_permille = spec->abrasiveness_permille;
                input.model.race_laps = spec->default_laps;
                input.model.pit_lane_us = spec->pit_lane_us;
                input.laps_done = done;
                input.current_compound = (Compound)c;
                input.current_age = done < 4 ? done : 4;
                input.compounds_used_mask = (int32_t)(1u << (unsigned)c);
                input.node_budget = 200000;
                StrategyPlan plan = strategy_fixed_baseline(&input);
                bool baseline_legal = strategy_evaluate_plan(&input, &plan, NULL) >= 0;
                StrategySearch search;
                TEST_ASSERT_TRUE(strategy_search_begin(&search, &input));
                strategy_search_run(&search);
                bool any_legal = search.top.size > 0;
                strategy_search_end(&search);
                if (any_legal && !baseline_legal) {
                    char message[96];
                    snprintf(message, sizeof message, "%s, %d laps done, compound %d", spec->key, (int)done, (int)c);
                    TEST_FAIL_MESSAGE(message);
                }
            }
        }
    }
}

/* Review (simulation) finding 2: plans with laps past the finish were read out
   of bounds before being rejected. They are now refused first. */
static void test_evaluate_rejects_out_of_range_laps(void)
{
    StrategyInput input = strategy_default_input();
    input.model.race_laps = 10;
    StrategyPlan plan = strategy_plan_empty(0, 0);
    strategy_plan_add_stint(&plan, COMPOUND_MEDIUM, 5);
    strategy_plan_add_stint(&plan, COMPOUND_HARD, 11);     /* past the finish */
    TEST_ASSERT_EQUAL_INT64(-1, strategy_evaluate_plan(&input, &plan, NULL));
    StrategyPlan backwards = strategy_plan_empty(0, 0);
    strategy_plan_add_stint(&backwards, COMPOUND_MEDIUM, 6);
    strategy_plan_add_stint(&backwards, COMPOUND_HARD, 4);  /* ends before it starts */
    TEST_ASSERT_EQUAL_INT64(-1, strategy_evaluate_plan(&input, &backwards, NULL));
    StrategyPlan wrong_start = strategy_plan_empty(3, 0);   /* does not start at laps_done */
    strategy_plan_add_stint(&wrong_start, COMPOUND_MEDIUM, 6);
    strategy_plan_add_stint(&wrong_start, COMPOUND_HARD, 10);
    TEST_ASSERT_EQUAL_INT64(-1, strategy_evaluate_plan(&input, &wrong_start, NULL));
}

/* Review (simulation) finding 8: a zero budget still makes progress (a caller's
   step loop must end). Also: results come out sorted by predicted time. */
static void test_step_zero_progresses_and_ties_follow_discovery(void)
{
    StrategyInput input = strategy_default_input();
    input.model.race_laps = 20;
    input.top_k = 10;
    StrategySearch search;
    TEST_ASSERT_TRUE(strategy_search_begin(&search, &input));
    int64_t before = search.nodes_generated;
    strategy_search_step(&search, 0);
    TEST_ASSERT_TRUE(search.nodes_generated > before || search.status != SEARCH_RUNNING);
    strategy_search_run(&search);
    RankedStrategy ranked[10];
    int32_t found = strategy_search_results(&search, ranked, 10);
    for (int32_t i = 1; i < found; i++) {
        TEST_ASSERT_TRUE(ranked[i - 1].predicted_us <= ranked[i].predicted_us);
    }
    strategy_search_end(&search);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_prefix_sum_evaluation_equals_lap_by_lap_sum);
    RUN_TEST(test_str1_every_result_obeys_rules_and_matches_evaluation);
    RUN_TEST(test_str2_small_races_match_independent_brute_force);
    RUN_TEST(test_str3_bound_keeps_top_k_and_generates_fewer_nodes);
    RUN_TEST(test_str4_budget_limit_is_respected_and_labelled);
    RUN_TEST(test_str5_node_accounting_adds_up);
    RUN_TEST(test_str6_batched_search_equals_single_run);
    RUN_TEST(test_safety_car_discount_makes_an_immediate_stop_attractive);
    RUN_TEST(test_display_tree_and_json);
    RUN_TEST(test_invalid_inputs_are_refused);
    RUN_TEST(test_fixed_baseline_is_legal_on_every_circuit);
    RUN_TEST(test_fixed_baseline_legal_whenever_a_legal_plan_exists);
    RUN_TEST(test_evaluate_rejects_out_of_range_laps);
    RUN_TEST(test_step_zero_progresses_and_ties_follow_discovery);
    return UNITY_END();
}
