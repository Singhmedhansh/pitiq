/* SIM tests: determinism, event order, standings, pit stops, safety car, memory. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/core/memory.h"
#include "pitiq/model/lap_time_model.h"
#include "pitiq/model/tyre_model.h"
#include "pitiq/sim/lab_demos.h"
#include "pitiq/sim/race_engine.h"

#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static Race *make(uint64_t seed, int32_t circuit, int32_t laps, int32_t cars)
{
    RaceConfig config = race_default_config();
    config.seed = seed;
    config.circuit_id = circuit;
    config.laps = laps;
    config.car_count = cars;
    Race *race = race_create(&config);
    TEST_ASSERT_NOT_NULL(race);
    return race;
}

static void test_sim1_same_seed_same_race(void)
{
    for (int32_t circuit = 0; circuit < CIRCUIT_COUNT; circuit++) {
        Race *a = make(42, circuit, 0, 20);
        Race *b = make(42, circuit, 0, 20);
        race_run_to_finish(a);
        race_run_to_finish(b);
        TEST_ASSERT_EQUAL_INT32(a->log_count, b->log_count);
        TEST_ASSERT_EQUAL_UINT32(a->log_hash, b->log_hash);
        TEST_ASSERT_EQUAL_INT64(a->clock_us, b->clock_us);
        for (int32_t i = 0; i < a->log_count; i++) {   /* field by field: struct padding is not data */
            TEST_ASSERT_EQUAL_INT64(a->log[i].time_us, b->log[i].time_us);
            TEST_ASSERT_EQUAL_INT(a->log[i].kind, b->log[i].kind);
            TEST_ASSERT_EQUAL_INT32(a->log[i].car_id, b->log[i].car_id);
            TEST_ASSERT_EQUAL_INT32(a->log[i].other_id, b->log[i].other_id);
            TEST_ASSERT_EQUAL_INT32(a->log[i].value, b->log[i].value);
            TEST_ASSERT_EQUAL_UINT32(a->log[i].sequence, b->log[i].sequence);
        }
        race_destroy(a);
        race_destroy(b);
    }
}

static void test_sim2_different_seeds_differ(void)
{
    Race *a = make(1, 0, 0, 20);
    Race *b = make(2, 0, 0, 20);
    race_run_to_finish(a);
    race_run_to_finish(b);
    TEST_ASSERT_NOT_EQUAL(a->log_hash, b->log_hash);
    race_destroy(a);
    race_destroy(b);
}

/* Standings order must always agree with an independent rule:
   more sector lines crossed first; equal -> crossed the latest line earlier. */
static void assert_standings_consistent(const Race *race)
{
    TEST_ASSERT_TRUE(dlist_check(&race->standings));
    for (const DListNode *node = race->standings.head; node != NULL && node->next != NULL; node = node->next) {
        const Driver *a = node->driver;
        const Driver *b = node->next->driver;
        TEST_ASSERT_TRUE(a->boundaries_crossed >= b->boundaries_crossed);
        if (a->boundaries_crossed == b->boundaries_crossed && b->boundaries_crossed > 0) {
            TEST_ASSERT_TRUE(a->crossing_us[a->boundaries_crossed % 4] <= b->crossing_us[b->boundaries_crossed % 4]);
        }
    }
}

static void test_sim3_sim4_standings_and_event_order(void)
{
    Race *race = make(7, 1, 0, 20);
    int64_t previous = 0;
    int32_t steps = 0;
    while (race_step_events(race, 1) == 1) {
        TEST_ASSERT_TRUE(race->clock_us >= previous);                 /* SIM-4 */
        previous = race->clock_us;
        if (++steps % 25 == 0) {
            assert_standings_consistent(race);                        /* SIM-3 */
            TEST_ASSERT_TRUE(fixed_pool_check(&race->event_pool));
            TEST_ASSERT_TRUE(binary_heap_check(&race->events.heap));
        }
    }
    assert_standings_consistent(race);
    TEST_ASSERT_TRUE(race->event_pool.peak_used < EVENT_POOL_CAPACITY);
    race_destroy(race);
}

static void test_sim5_every_car_finishes_or_retires(void)
{
    for (int32_t circuit = 0; circuit < CIRCUIT_COUNT; circuit++) {
        Race *race = make(99, circuit, 0, 20);
        race_run_to_finish(race);
        TEST_ASSERT_TRUE(race->finished);
        TEST_ASSERT_EQUAL_INT32(race->config.laps, race->leader_laps);
        int32_t finished = 0, retired = 0;
        for (int32_t i = 0; i < race->car_count; i++) {
            const Driver *d = &race->drivers[i];
            TEST_ASSERT_NOT_EQUAL(DRIVER_RUNNING, d->status);
            if (d->status == DRIVER_FINISHED) {
                finished++;
                TEST_ASSERT_TRUE(d->laps_completed >= race->config.laps - 5);
                TEST_ASSERT_TRUE(d->laps_completed <= race->config.laps);
            } else {
                retired++;
            }
        }
        TEST_ASSERT_EQUAL_INT32(race->car_count, finished + retired);
        TEST_ASSERT_EQUAL_INT32(retired, race->retired_count);
        TEST_ASSERT_EQUAL_INT32(finished, race->standings.size);
        TEST_ASSERT_EQUAL_INT32(race->lap_bst.size, race->lap_avl.size);
        TEST_ASSERT_TRUE(bst_check(&race->lap_bst));
        TEST_ASSERT_TRUE(avl_check(&race->lap_avl));
        race_destroy(race);
    }
}

static void test_sim6_lap_time_rises_with_tyre_age(void)
{
    LapModel model = {81000000, 1000, 53, 22500000};
    for (int32_t c = 0; c < COMPOUND_COUNT; c++) {
        int64_t previous = 0;
        for (int32_t age = 0; age < 50; age++) {
            int64_t t = lap_time_us(&model, (Compound)c, age, 20, 0, WEATHER_DRY);
            TEST_ASSERT_TRUE(t > previous);
            previous = t;
        }
    }
    /* Fuel burn makes later laps faster on the same tyre age. */
    TEST_ASSERT_TRUE(lap_time_us(&model, COMPOUND_MEDIUM, 5, 40, 0, WEATHER_DRY)
                     < lap_time_us(&model, COMPOUND_MEDIUM, 5, 10, 0, WEATHER_DRY));
}

static void test_sim7_no_on_track_overtakes_behind_safety_car(void)
{
    RaceConfig config = race_default_config();
    config.seed = 11;
    config.incidents = false;
    Race *race = race_create(&config);
    race_advance_laps(race, 10);
    TEST_ASSERT_TRUE(race_force_safety_car(race));
    race_step_events(race, 1);
    TEST_ASSERT_EQUAL_INT(NEUTRAL_SC, race->neutral);
    int64_t deployed = race->clock_us;
    /* Gaps compress behind the safety car. */
    int64_t gap_before = race_gap_to_leader_us(race, race->standings.tail->driver);
    while (race->neutral == NEUTRAL_SC && race_step_events(race, 1) == 1) {
    }
    int64_t ended = race->clock_us;
    int32_t on_track = 0;
    for (int32_t i = 0; i < race->log_count; i++) {
        const LogEntry *e = &race->log[i];
        if (e->kind == LOG_OVERTAKE && e->value == 0 && e->time_us > deployed + 30000000 && e->time_us < ended) {
            on_track++;   /* allow cars already alongside when the SC came out (first 30 s) */
        }
    }
    TEST_ASSERT_EQUAL_INT32(0, on_track);
    TEST_ASSERT_TRUE(race->safety_cars == 1);
    race_advance_laps(race, 1);
    int32_t laps_down = race_laps_down(race, race->standings.tail->driver);
    int64_t gap_after = race_gap_to_leader_us(race, race->standings.tail->driver);
    TEST_ASSERT_TRUE(laps_down > 0 || gap_before < 0 || gap_after < gap_before);
    race_destroy(race);
}

static void test_sim8_pit_stop_effects(void)
{
    Race *race = make(5, 0, 0, 20);
    race_run_to_finish(race);
    int32_t stops = 0;
    for (int32_t i = 0; i < race->car_count; i++) {
        const Driver *d = &race->drivers[i];
        TEST_ASSERT_TRUE(slist_check(&d->pit_history));
        for (const SListNode *node = d->pit_history.head; node != NULL; node = node->next) {
            stops++;
            TEST_ASSERT_TRUE(node->stop.stationary_us >= STATIONARY_BASE_US);
            TEST_ASSERT_TRUE(node->stop.stationary_us <= STATIONARY_MAX_US);
            int64_t lane = node->stop.total_loss_us - node->stop.stationary_us;
            TEST_ASSERT_TRUE(lane >= race->model.pit_lane_us / 2 && lane <= race->model.pit_lane_us);
            TEST_ASSERT_NOT_EQUAL(0, node->stop.lap);
        }
    }
    TEST_ASSERT_TRUE(stops >= race->car_count / 2);
    int32_t pit_logs = 0;
    for (int32_t i = 0; i < race->log_count; i++) {
        pit_logs += race->log[i].kind == LOG_PIT;
    }
    TEST_ASSERT_EQUAL_INT32(stops, pit_logs);
    race_destroy(race);
    /* Tyre age resets at a stop. */
    race = make(5, 0, 0, 20);
    Driver *d = &race->drivers[0];
    while (d->pit_history.size == 0 && race_step_events(race, 1) == 1) {
    }
    TEST_ASSERT_EQUAL_INT32(0, d->tyre.age_laps);
    TEST_ASSERT_TRUE(d->in_pit_lane);
    race_destroy(race);
}

static void test_sim10_repeated_create_destroy_and_allocation_failures(void)
{
    for (int32_t i = 0; i < 1000; i++) {
        Race *race = make((uint64_t)i, i % 3, 5, 2);
        if (i % 50 == 0) {
            race_run_to_finish(race);
        }
        race_destroy(race);
    }
    /* Every possible allocation failure during creation: NULL and no leak, or a working race. */
    RaceConfig config = race_default_config();
    config.car_count = 4;
    config.laps = 8;
    int64_t before = pitiq_total_allocations();
    Race *probe = race_create(&config);
    int64_t needed = pitiq_total_allocations() - before;
    race_destroy(probe);
    for (int64_t n = 0; n < needed + 5; n++) {
        pitiq_fail_allocation_after(n);
        Race *race = race_create(&config);
        pitiq_fail_allocation_after(-1);
        if (race != NULL) {
            race_run_to_finish(race);
            race_destroy(race);
        }
    }
}

static void test_lookup_tables_and_queries(void)
{
    Race *race = make(3, 2, 20, 20);
    race_advance_laps(race, 5);
    for (int32_t i = 0; i < race->car_count; i++) {
        TEST_ASSERT_EQUAL_PTR(&race->drivers[i], race_find_driver(race, race->drivers[i].code));
        TEST_ASSERT_EQUAL_INT32(i, race_find_driver(race, race->drivers[i].code)->id);
    }
    TEST_ASSERT_NULL(race_find_driver(race, "XYZ"));
    TEST_ASSERT_NOT_NULL(race_find_team(race, "VRT"));
    TEST_ASSERT_TRUE(chained_hash_check(&race->driver_index));
    TEST_ASSERT_TRUE(open_hash_check(&race->team_index));
    TEST_ASSERT_EQUAL_INT64(0, race_gap_to_leader_us(race, race->standings.head->driver));
    for (const DListNode *node = race->standings.head->next; node != NULL; node = node->next) {
        int64_t gap = race_gap_to_leader_us(race, node->driver);
        TEST_ASSERT_TRUE(gap == -1 || gap >= 0);
    }
    TEST_ASSERT_TRUE(race_force_retirement(race, 3));
    race_step_events(race, 1);
    TEST_ASSERT_EQUAL(DRIVER_RETIRED, race->drivers[3].status);
    TEST_ASSERT_NULL(race->standing_node[3]);
    TEST_ASSERT_EQUAL_INT32(race->car_count, race_position_of(race, 3));
    TEST_ASSERT_FALSE(race_force_retirement(race, 3));
    TEST_ASSERT_TRUE(race_force_rain(race));
    race_step_events(race, 1);
    TEST_ASSERT_EQUAL(WEATHER_WET, race->weather);
    int32_t indices[OUTBOX_CAPACITY];
    TEST_ASSERT_TRUE(race_drain_outbox(race, indices, OUTBOX_CAPACITY) > 0);
    race_destroy(race);
}

/* Regression: before the start, plans must still use two dry compounds. */
static void test_pre_race_plans_obey_two_compound_rule(void)
{
    for (int32_t circuit = 0; circuit < CIRCUIT_COUNT; circuit++) {
        Race *race = make(2026, circuit, 0, 20);
        for (int32_t car = 0; car < race->car_count; car++) {
            StrategyInput input = race_strategy_input(race, &race->drivers[car]);
            TEST_ASSERT_TRUE(input.choose_start_compound);
            TEST_ASSERT_EQUAL_INT32(0, input.compounds_used_mask);
            input.max_stops = 3;
            StrategySearch search;
            TEST_ASSERT_TRUE(strategy_search_begin(&search, &input));
            strategy_search_run(&search);
            RankedStrategy ranked[STRATEGY_MAX_K];
            int32_t n = strategy_search_results(&search, ranked, STRATEGY_MAX_K);
            for (int32_t i = 0; i < n; i++) {
                int32_t mask = 0;
                for (int32_t s = 0; s < ranked[i].plan.stint_count; s++) {
                    mask |= 1 << ranked[i].plan.stints[s].compound;
                }
                TEST_ASSERT_TRUE_MESSAGE(mask != 1 && mask != 2 && mask != 4, "plan uses a single compound");
            }
            strategy_search_end(&search);
            /* The plan each car actually races with obeys the rule too. */
            int32_t mask = 0;
            for (int32_t s = 0; s < race->drivers[car].plan.stint_count; s++) {
                mask |= 1 << race->drivers[car].plan.stints[s].compound;
            }
            TEST_ASSERT_TRUE(mask != 1 && mask != 2 && mask != 4);
        }
        race_destroy(race);
    }
}

static void test_bad_configurations_are_refused(void)
{
    RaceConfig config = race_default_config();
    config.circuit_id = 7;
    TEST_ASSERT_NULL(race_create(&config));
    config = race_default_config();
    config.car_count = 1;
    TEST_ASSERT_NULL(race_create(&config));
    config = race_default_config();
    config.laps = 500;
    TEST_ASSERT_NULL(race_create(&config));
}

static void test_lab_demos_produce_traces(void)
{
    Race *race = make(2026, 0, 0, 20);
    race_advance_laps(race, 25);
    const char *names[] = {"slist", "dlist", "clist", "array_stack", "linked_stack", "simple_queue", "circular_queue",
                           "priority_queue", "heap_sort", "nary_tree", "bst", "avl", "hash_chaining", "hash_open"};
    for (int i = 0; i < 14; i++) {
        JsonWriter w;
        json_init(&w);
        TEST_ASSERT_TRUE_MESSAGE(lab_demo_run(names[i], race, &w), names[i]);
        TEST_ASSERT_FALSE(w.failed);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(w.text, "\"line\":"), names[i]);    /* at least one step */
        json_destroy(&w);
    }
    JsonWriter w;
    json_init(&w);
    TEST_ASSERT_FALSE(lab_demo_run("no_such_demo", race, &w));
    json_destroy(&w);
    race_destroy(race);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sim1_same_seed_same_race);
    RUN_TEST(test_sim2_different_seeds_differ);
    RUN_TEST(test_sim3_sim4_standings_and_event_order);
    RUN_TEST(test_sim5_every_car_finishes_or_retires);
    RUN_TEST(test_sim6_lap_time_rises_with_tyre_age);
    RUN_TEST(test_sim7_no_on_track_overtakes_behind_safety_car);
    RUN_TEST(test_sim8_pit_stop_effects);
    RUN_TEST(test_sim10_repeated_create_destroy_and_allocation_failures);
    RUN_TEST(test_lookup_tables_and_queries);
    RUN_TEST(test_pre_race_plans_obey_two_compound_rule);
    RUN_TEST(test_bad_configurations_are_refused);
    RUN_TEST(test_lab_demos_produce_traces);
    return UNITY_END();
}
