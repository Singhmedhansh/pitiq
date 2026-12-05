#include "pitiq/bench/benchmarks.h"

#include "pitiq/adt/driver.h"
#include "pitiq/core/clock.h"
#include "pitiq/core/memory.h"
#include "pitiq/core/pcg32.h"
#include "pitiq/dsa/avl.h"
#include "pitiq/dsa/binary_heap.h"
#include "pitiq/dsa/bst.h"
#include "pitiq/dsa/circular_queue.h"
#include "pitiq/dsa/dlist.h"
#include "pitiq/dsa/hash_chaining.h"
#include "pitiq/dsa/simple_queue.h"
#include "pitiq/dsa/sort.h"
#include "pitiq/sim/circuit.h"
#include "pitiq/strategy/strategy_search.h"

#include <stdio.h>
#include <string.h>

#define BENCH_SEED 20261205u
#define LOOKUPS 2000
#define EVENT_OPERATIONS 5000
#define TREE_SEARCHES 5000
#define QUEUE_OPERATIONS 100000
#define QUEUE_CAPACITY 1024

static const int32_t SIZES[BENCH_CASE_COUNT][BENCH_MAX_SIZES] = {
    {100, 1000, 10000},   /* drivers in the lookup table */
    {100, 1000, 10000},   /* pending events */
    {1000, 4000, 10000},  /* lap records */
    {100, 1000, 5000},    /* items to sort */
    {0, 1, 2},            /* circuit id */
    {256, 1024, 4096},    /* queue capacity */
};
static const int32_t QUICK_SIZES[BENCH_CASE_COUNT][BENCH_MAX_SIZES] = {
    {100, 1000, 0}, {100, 1000, 0}, {500, 2000, 0}, {100, 1000, 0}, {0, 2, 0}, {256, 1024, 0},
};

BenchOptions bench_default_options(void)
{
    BenchOptions options;
    options.samples = 21;
    options.warmups = 5;
    options.min_sample_ns = 10000000;   /* 10 ms */
    options.quick = false;
    return options;
}

int32_t bench_size_count(BenchCase which, bool quick)
{
    (void)which;
    return quick ? 2 : 3;
}

int32_t bench_size(BenchCase which, int32_t size_index, bool quick)
{
    return quick ? QUICK_SIZES[which][size_index] : SIZES[which][size_index];
}

const char *bench_case_key(BenchCase which)
{
    static const char *const KEYS[BENCH_CASE_COUNT] = {"lookup", "events", "trees", "sort", "strategy", "queues"};
    return KEYS[which];
}

int64_t bench_timer_resolution_ns(void)
{
    int64_t smallest = INT64_MAX;
    for (int i = 0; i < 200; i++) {
        int64_t a = pitiq_clock_ns();
        int64_t b = pitiq_clock_ns();
        while (b == a) {
            b = pitiq_clock_ns();
        }
        if (b - a < smallest) {
            smallest = b - a;
        }
    }
    return smallest;
}

/* ------------------------------------------------------------------ */
/* Timing harness                                                      */
/* ------------------------------------------------------------------ */

typedef struct Measurement {
    int64_t    median_ns;
    int64_t    q1_ns;
    int64_t    q3_ns;
    int64_t    repetitions;
    OpCounters ops;
    int64_t    allocations;
    int64_t    result;           /* something the run computed, so it cannot be optimised away */
} Measurement;

/* One "run" of an implementation: fills counters, returns a checksum. */
typedef int64_t (*RunFunction)(void *context, OpCounters *counters);

static int64_t run_counted(RunFunction run, void *context, OpCounters *counters)
{
    counters_reset(counters);
    return run(context, counters);
}

static bool measure(RunFunction run, void *context, const BenchOptions *options, Measurement *m)
{
    int64_t before = pitiq_total_allocations();
    m->result = run_counted(run, context, &m->ops);           /* counted run */
    m->allocations = pitiq_total_allocations() - before;

    OpCounters scratch;
    for (int32_t i = 0; i < options->warmups; i++) {
        run_counted(run, context, &scratch);                  /* warm-up: discarded */
    }
    /* Calibrate repetitions so each sample lasts at least min_sample_ns. */
    int64_t repetitions = 1;
    for (;;) {
        int64_t start = pitiq_clock_ns();
        for (int64_t r = 0; r < repetitions; r++) {
            run_counted(run, context, &scratch);
        }
        int64_t elapsed = pitiq_clock_ns() - start;
        if (elapsed >= options->min_sample_ns || repetitions >= (1 << 20)) {
            break;
        }
        repetitions *= 2;
    }
    m->repetitions = repetitions;

    SortItem samples[64];
    int32_t count = options->samples > 64 ? 64 : options->samples;
    for (int32_t s = 0; s < count; s++) {
        int64_t start = pitiq_clock_ns();
        for (int64_t r = 0; r < repetitions; r++) {
            run_counted(run, context, &scratch);
        }
        samples[s].key = (pitiq_clock_ns() - start) / repetitions;
        samples[s].id = s;
    }
    heap_sort(samples, count, NULL, NULL);                    /* our own heap sort orders the samples */
    m->median_ns = samples[count / 2].key;
    m->q1_ns = samples[count / 4].key;
    m->q3_ns = samples[(3 * count) / 4].key;
    return true;
}

static void write_counters(JsonWriter *out, const OpCounters *c)
{
    json_begin_object(out);
    json_key_int(out, "comparisons", c->comparisons);
    json_key_int(out, "pointerWrites", c->pointer_writes);
    json_key_int(out, "elementMoves", c->element_moves);
    json_key_int(out, "nodeVisits", c->node_visits);
    json_key_int(out, "probes", c->probes);
    json_key_int(out, "rotations", c->rotations);
    json_key_int(out, "allocations", c->allocations);
    json_end_object(out);
}

static void write_measurement(JsonWriter *out, const char *key, const char *label, const Measurement *m)
{
    json_key(out, key);
    json_begin_object(out);
    json_key_string(out, "label", label);
    json_key_int(out, "medianNs", m->median_ns);
    json_key_int(out, "q1Ns", m->q1_ns);
    json_key_int(out, "q3Ns", m->q3_ns);
    json_key_int(out, "repetitionsPerSample", m->repetitions);
    json_key_int(out, "allocationsPerRun", m->allocations);
    json_key_int(out, "result", m->result);
    json_key(out, "ops");
    write_counters(out, &m->ops);
    json_end_object(out);
}

static int64_t total_ops(const OpCounters *c)
{
    return c->comparisons + c->pointer_writes + c->element_moves + c->node_visits + c->probes;
}

/* ------------------------------------------------------------------ */
/* Case 1: driver lookup — doubly linked list vs chained hash table    */
/* ------------------------------------------------------------------ */

typedef struct LookupContext {
    Driver      *drivers;
    int32_t      count;
    DList        list;
    ChainedHash  table;
    int32_t      queries[LOOKUPS];
} LookupContext;

static int64_t run_list_lookup(void *context, OpCounters *counters)
{
    LookupContext *c = context;
    int64_t found = 0;
    counters_reset(&c->list.counters);
    for (int32_t q = 0; q < LOOKUPS; q++) {
        DListNode *node = dlist_find_code(&c->list, c->drivers[c->queries[q]].code);
        found += node != NULL ? node->driver->id : -1;
    }
    *counters = c->list.counters;
    return found;
}

static int64_t run_hash_lookup(void *context, OpCounters *counters)
{
    LookupContext *c = context;
    int64_t found = 0;
    counters_reset(&c->table.counters);
    for (int32_t q = 0; q < LOOKUPS; q++) {
        Driver *driver = chained_hash_find(&c->table, c->drivers[c->queries[q]].code);
        found += driver != NULL ? driver->id : -1;
    }
    *counters = c->table.counters;
    return found;
}

static bool bench_lookup(int32_t n, const BenchOptions *options, JsonWriter *out)
{
    LookupContext *c = pitiq_calloc(1, sizeof *c);
    if (c == NULL) {
        return false;
    }
    c->drivers = pitiq_calloc((size_t)n, sizeof(Driver));
    c->count = n;
    dlist_init(&c->list);
    bool ok = c->drivers != NULL && chained_hash_create(&c->table, 16);
    Pcg32 rng;
    pcg32_seed(&rng, BENCH_SEED, 1);
    for (int32_t i = 0; i < n && ok; i++) {
        char code[16];
        snprintf(code, sizeof code, "D%05d", (int)(i % 100000));
        memcpy(c->drivers[i].code, code, 7);
        c->drivers[i].id = i;
        ok = dlist_push_back(&c->list, &c->drivers[i]) != NULL && chained_hash_insert(&c->table, code, &c->drivers[i]);
    }
    for (int32_t q = 0; q < LOOKUPS; q++) {
        c->queries[q] = (int32_t)pcg32_below(&rng, (uint32_t)n);
    }
    Measurement a, b;
    ok = ok && measure(run_list_lookup, c, options, &a) && measure(run_hash_lookup, c, options, &b);
    if (ok) {
        json_key_int(out, "operations", LOOKUPS);
        write_measurement(out, "a", "Doubly linked list: linear search", &a);
        write_measurement(out, "b", "Hash table (separate chaining)", &b);
        json_key_bool(out, "sameAnswers", a.result == b.result);
        json_key_int(out, "loadFactorPermille", (int64_t)c->table.size * 1000 / c->table.bucket_count);
        json_key_int(out, "longestChain", chained_hash_longest_chain(&c->table));
    }
    dlist_destroy(&c->list);
    chained_hash_destroy(&c->table);
    pitiq_free(c->drivers);
    pitiq_free(c);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Case 2: next event — linear scan of an array vs binary min-heap     */
/* ------------------------------------------------------------------ */

typedef struct EventContext {
    HeapItem *initial;
    HeapItem *work;
    int32_t   count;
    int64_t   increments[EVENT_OPERATIONS];
    BinaryHeap heap;
} EventContext;

static bool earlier(const HeapItem *a, const HeapItem *b)
{
    if (a->primary != b->primary) return a->primary < b->primary;
    return a->sequence < b->sequence;
}

/* Linear version: find the minimum by scanning, replace it with the next event. */
static int64_t run_linear_events(void *context, OpCounters *counters)
{
    EventContext *c = context;
    memcpy(c->work, c->initial, sizeof(HeapItem) * (size_t)c->count);
    counters->element_moves += c->count;
    int64_t checksum = 0;
    uint32_t sequence = (uint32_t)c->count;
    for (int32_t op = 0; op < EVENT_OPERATIONS; op++) {
        int32_t best = 0;
        for (int32_t i = 1; i < c->count; i++) {        /* O(n) scan */
            counters->comparisons++;
            if (earlier(&c->work[i], &c->work[best])) {
                best = i;
            }
        }
        checksum += c->work[best].primary;
        c->work[best].primary += c->increments[op];      /* this car's next event */
        c->work[best].sequence = sequence++;
        counters->element_moves++;
    }
    return checksum;
}

static int64_t run_heap_events(void *context, OpCounters *counters)
{
    EventContext *c = context;
    binary_heap_clear(&c->heap);
    counters_reset(&c->heap.counters);
    binary_heap_build(&c->heap, c->initial, c->count);   /* O(n) */
    int64_t checksum = 0;
    uint32_t sequence = (uint32_t)c->count;
    for (int32_t op = 0; op < EVENT_OPERATIONS; op++) {
        HeapItem next;
        binary_heap_peek(&c->heap, &next);
        checksum += next.primary;
        next.primary += c->increments[op];
        next.sequence = sequence++;
        binary_heap_replace_root(&c->heap, next);        /* O(log n) */
    }
    *counters = c->heap.counters;
    return checksum;
}

static bool bench_events(int32_t n, const BenchOptions *options, JsonWriter *out)
{
    EventContext *c = pitiq_calloc(1, sizeof *c);
    if (c == NULL) {
        return false;
    }
    c->count = n;
    c->initial = pitiq_calloc((size_t)n, sizeof(HeapItem));
    c->work = pitiq_calloc((size_t)n, sizeof(HeapItem));
    bool ok = c->initial != NULL && c->work != NULL && binary_heap_create(&c->heap, HEAP_MIN, n, 0);
    Pcg32 rng;
    pcg32_seed(&rng, BENCH_SEED, 2);
    for (int32_t i = 0; i < n && ok; i++) {
        c->initial[i].primary = pcg32_range(&rng, 0, 30000000);  /* events in the next 30 s */
        c->initial[i].sequence = (uint32_t)i;
        c->initial[i].payload = i;
    }
    for (int32_t op = 0; op < EVENT_OPERATIONS; op++) {
        c->increments[op] = pcg32_range(&rng, 25000000, 30000000);  /* a sector later */
    }
    Measurement a, b;
    ok = ok && measure(run_linear_events, c, options, &a) && measure(run_heap_events, c, options, &b);
    if (ok) {
        json_key_int(out, "operations", EVENT_OPERATIONS);
        write_measurement(out, "a", "Unsorted array: linear scan for the earliest", &a);
        write_measurement(out, "b", "Binary min-heap", &b);
        json_key_bool(out, "sameAnswers", a.result == b.result);
    }
    binary_heap_destroy(&c->heap);
    pitiq_free(c->initial);
    pitiq_free(c->work);
    pitiq_free(c);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Case 3: BST vs AVL on nearly sorted lap times                       */
/* ------------------------------------------------------------------ */

typedef struct TreeContext {
    LapRecord *records;
    int32_t    count;
    int32_t    queries[TREE_SEARCHES];
    Bst        bst;
    Avl        avl;
    bool       insert_phase;
} TreeContext;

static int64_t run_bst(void *context, OpCounters *counters)
{
    TreeContext *c = context;
    int64_t found = 0;
    if (c->insert_phase) {
        bst_destroy(&c->bst);
        counters_reset(&c->bst.counters);
        for (int32_t i = 0; i < c->count; i++) {
            bst_insert(&c->bst, c->records[i]);
        }
        found = bst_height(c->bst.root);
    } else {
        counters_reset(&c->bst.counters);
        for (int32_t q = 0; q < TREE_SEARCHES; q++) {
            found += bst_search(&c->bst, &c->records[c->queries[q]]) != NULL;
        }
    }
    *counters = c->bst.counters;
    return found;
}

static int64_t run_avl(void *context, OpCounters *counters)
{
    TreeContext *c = context;
    int64_t found = 0;
    if (c->insert_phase) {
        avl_destroy(&c->avl);
        counters_reset(&c->avl.counters);
        for (int32_t i = 0; i < c->count; i++) {
            avl_insert(&c->avl, c->records[i]);
        }
        found = avl_height(c->avl.root);
    } else {
        counters_reset(&c->avl.counters);
        for (int32_t q = 0; q < TREE_SEARCHES; q++) {
            found += avl_search(&c->avl, &c->records[c->queries[q]]) != NULL;
        }
    }
    *counters = c->avl.counters;
    return found;
}

static bool bench_trees(int32_t n, const BenchOptions *options, JsonWriter *out)
{
    TreeContext *c = pitiq_calloc(1, sizeof *c);
    if (c == NULL) {
        return false;
    }
    c->count = n;
    c->records = pitiq_calloc((size_t)n, sizeof(LapRecord));
    bst_init(&c->bst);
    avl_init(&c->avl);
    bool ok = c->records != NULL;
    Pcg32 rng;
    pcg32_seed(&rng, BENCH_SEED, 3);
    /* Lap times that mostly get faster as fuel burns off, with a little noise:
       the order a race really produces. */
    for (int32_t i = 0; i < n && ok; i++) {
        c->records[i].lap_time_us = 95000000 - (int64_t)i * 1000 + pcg32_range(&rng, -1500, 1500);
        c->records[i].driver_id = (int32_t)(i % 20);
        c->records[i].lap = i;
    }
    for (int32_t q = 0; q < TREE_SEARCHES; q++) {
        c->queries[q] = (int32_t)pcg32_below(&rng, (uint32_t)n);
    }
    Measurement insert_a, insert_b, search_a, search_b;
    BenchOptions lighter = *options;
    lighter.warmups = 1;                     /* inserting into a degenerate BST is slow */
    c->insert_phase = true;
    ok = ok && measure(run_bst, c, &lighter, &insert_a) && measure(run_avl, c, &lighter, &insert_b);
    c->insert_phase = false;
    ok = ok && measure(run_bst, c, options, &search_a) && measure(run_avl, c, options, &search_b);
    if (ok) {
        json_key_int(out, "operations", TREE_SEARCHES);
        write_measurement(out, "a", "Binary search tree: search", &search_a);
        write_measurement(out, "b", "AVL tree: search", &search_b);
        write_measurement(out, "insertA", "Binary search tree: build", &insert_a);
        write_measurement(out, "insertB", "AVL tree: build", &insert_b);
        json_key_int(out, "heightA", bst_height(c->bst.root));
        json_key_int(out, "heightB", avl_height(c->avl.root));
        json_key_bool(out, "sameAnswers", search_a.result == search_b.result);
    }
    bst_destroy(&c->bst);
    avl_destroy(&c->avl);
    pitiq_free(c->records);
    pitiq_free(c);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Case 4: bubble sort vs heap sort                                    */
/* ------------------------------------------------------------------ */

typedef struct SortContext {
    SortItem *input;
    SortItem *work;
    int32_t   count;
} SortContext;

static int64_t run_bubble(void *context, OpCounters *counters)
{
    SortContext *c = context;
    memcpy(c->work, c->input, sizeof(SortItem) * (size_t)c->count);
    bubble_sort(c->work, c->count, counters);
    return c->work[0].key + c->work[c->count - 1].key + sort_is_sorted(c->work, c->count);
}

static int64_t run_heapsort(void *context, OpCounters *counters)
{
    SortContext *c = context;
    memcpy(c->work, c->input, sizeof(SortItem) * (size_t)c->count);
    heap_sort(c->work, c->count, counters, NULL);
    return c->work[0].key + c->work[c->count - 1].key + sort_is_sorted(c->work, c->count);
}

static bool bench_sort(int32_t n, const BenchOptions *options, JsonWriter *out)
{
    SortContext c;
    c.count = n;
    c.input = pitiq_calloc((size_t)n, sizeof(SortItem));
    c.work = pitiq_calloc((size_t)n, sizeof(SortItem));
    bool ok = c.input != NULL && c.work != NULL;
    Pcg32 rng;
    pcg32_seed(&rng, BENCH_SEED, 4);
    for (int32_t i = 0; i < n && ok; i++) {
        c.input[i].key = pcg32_range(&rng, 80000000, 95000000);   /* race times to classify */
        c.input[i].id = i;
    }
    Measurement a, b;
    BenchOptions lighter = *options;
    lighter.warmups = 1;
    ok = ok && measure(run_bubble, &c, &lighter, &a) && measure(run_heapsort, &c, options, &b);
    if (ok) {
        write_measurement(out, "a", "Bubble sort", &a);
        write_measurement(out, "b", "Heap sort", &b);
        json_key_bool(out, "sameAnswers", a.result == b.result);
    }
    pitiq_free(c.input);
    pitiq_free(c.work);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Case 5: fixed-rule baseline vs tree search                          */
/* ------------------------------------------------------------------ */

typedef struct StrategyContext {
    StrategyInput input;
    int64_t       nodes;
    int64_t       evaluated;
    int32_t       status;
    StrategyPlan  best;
} StrategyContext;

static int64_t run_fixed(void *context, OpCounters *counters)
{
    StrategyContext *c = context;
    StrategyPlan plan = strategy_fixed_baseline(&c->input);
    counters->node_visits = 1;
    return strategy_evaluate_plan(&c->input, &plan, NULL);
}

static int64_t run_tree(void *context, OpCounters *counters)
{
    StrategyContext *c = context;
    StrategySearch search;
    if (!strategy_search_begin(&search, &c->input)) {
        return -1;
    }
    strategy_search_run(&search);
    RankedStrategy best[1];
    int64_t time = strategy_search_results(&search, best, 1) == 1 ? best[0].predicted_us : -1;
    counters->node_visits = search.nodes_generated;
    counters->comparisons = search.top.counters.comparisons;
    counters->element_moves = search.stack.counters.element_moves;
    c->nodes = search.nodes_generated;
    c->evaluated = search.strategies_evaluated;
    c->status = (int32_t)search.status;
    c->best = best[0].plan;
    strategy_search_end(&search);
    return time;
}

static bool bench_strategy(int32_t circuit_id, const BenchOptions *options, JsonWriter *out)
{
    const CircuitSpec *spec = circuit_spec(circuit_id);
    StrategyContext c;
    memset(&c, 0, sizeof c);
    c.input = strategy_default_input();
    c.input.model.base_lap_us = spec->base_lap_us;
    c.input.model.abrasiveness_permille = spec->abrasiveness_permille;
    c.input.model.race_laps = spec->default_laps;
    c.input.model.pit_lane_us = spec->pit_lane_us;
    c.input.pit_loss_us = spec->pit_lane_us + EXPECTED_STATIONARY_US;
    c.input.pit_loss_discounted_us = c.input.pit_loss_us;
    c.input.max_stops = 3;
    c.input.lap_step = 1;
    c.input.node_budget = 3000000;
    Measurement a, b;
    BenchOptions lighter = *options;
    lighter.warmups = 1;
    bool ok = measure(run_fixed, &c, options, &a) && measure(run_tree, &c, &lighter, &b);
    if (ok) {
        char description[64];
        json_key_string(out, "circuit", spec->key);
        json_key_int(out, "laps", spec->default_laps);
        write_measurement(out, "a", "Fixed rule: fewest legal stops, equal stints, medium/hard", &a);
        write_measurement(out, "b", "Tree search (stack DFS + branch and bound, max 3 stops, every lap)", &b);
        json_key_int(out, "predictedA", a.result);
        json_key_int(out, "predictedB", b.result);
        /* -1 means a plan broke a rule: never report it as a time difference. */
        if (a.result > 0 && b.result > 0) {
            json_key_int(out, "predictedGainUs", a.result - b.result);
        } else {
            json_key(out, "predictedGainUs");
            json_null(out);
        }
        json_key_int(out, "nodesGenerated", c.nodes);
        json_key_int(out, "strategiesEvaluated", c.evaluated);
        json_key_string(out, "searchStatus", search_status_name((SearchStatus)c.status));
        strategy_plan_describe(&c.best, description, (int32_t)sizeof description);
        json_key_string(out, "bestPlan", description);
        StrategyPlan fixed = strategy_fixed_baseline(&c.input);
        strategy_plan_describe(&fixed, description, (int32_t)sizeof description);
        json_key_string(out, "fixedPlan", description);
    }
    return ok;
}

/* ------------------------------------------------------------------ */
/* Case 6: linear queue (compacting when falsely full) vs circular     */
/* ------------------------------------------------------------------ */

typedef struct QueueContext {
    int32_t capacity;
    uint8_t pattern[QUEUE_OPERATIONS];   /* 1 = enqueue, 0 = dequeue */
    int64_t false_full;
} QueueContext;

static int64_t run_linear_queue(void *context, OpCounters *counters)
{
    QueueContext *c = context;
    SimpleQueue queue;
    if (!simple_queue_create(&queue, c->capacity)) {
        return -1;
    }
    int64_t checksum = 0;
    int64_t compactions = 0;
    for (int32_t op = 0; op < QUEUE_OPERATIONS; op++) {
        QueueItem item = queue_item_value(op, 0);
        if (c->pattern[op]) {
            if (!simple_queue_enqueue(&queue, item) && queue.front > 0) {
                /* "False full": shift every item back to index 0, then retry. O(n). */
                int32_t size = simple_queue_size(&queue);
                for (int32_t i = 0; i < size; i++) {
                    queue.items[i] = queue.items[queue.front + i];
                    queue.counters.element_moves++;
                }
                queue.front = 0;
                queue.rear = size - 1;
                compactions++;
                simple_queue_enqueue(&queue, item);
            }
        } else if (simple_queue_dequeue(&queue, &item)) {
            checksum += item.value;
        }
    }
    c->false_full = compactions;
    *counters = queue.counters;
    simple_queue_destroy(&queue);
    return checksum;
}

static int64_t run_circular_queue(void *context, OpCounters *counters)
{
    QueueContext *c = context;
    CircularQueue queue;
    if (!circular_queue_create(&queue, c->capacity, CQ_REJECT_WHEN_FULL)) {
        return -1;
    }
    int64_t checksum = 0;
    for (int32_t op = 0; op < QUEUE_OPERATIONS; op++) {
        QueueItem item = queue_item_value(op, 0);
        if (c->pattern[op]) {
            circular_queue_enqueue(&queue, item);
        } else if (circular_queue_dequeue(&queue, &item)) {
            checksum += item.value;
        }
    }
    *counters = queue.counters;
    circular_queue_destroy(&queue);
    return checksum;
}

static bool bench_queues(int32_t capacity, const BenchOptions *options, JsonWriter *out)
{
    QueueContext *c = pitiq_calloc(1, sizeof *c);
    if (c == NULL) {
        return false;
    }
    c->capacity = capacity;
    Pcg32 rng;
    pcg32_seed(&rng, BENCH_SEED, 6);
    /* Keep the queue around half full: enqueue more often while it is small. */
    int32_t size = 0;
    for (int32_t op = 0; op < QUEUE_OPERATIONS; op++) {
        uint32_t enqueue_chance = size < capacity / 2 ? 65u : 35u;
        bool enqueue = size == 0 || (size < capacity && pcg32_below(&rng, 100u) < enqueue_chance);
        c->pattern[op] = enqueue ? 1 : 0;
        size += enqueue ? 1 : -1;
    }
    Measurement a, b;
    bool ok = measure(run_linear_queue, c, options, &a);
    int64_t compactions = c->false_full;
    ok = ok && measure(run_circular_queue, c, options, &b);
    if (ok) {
        json_key_int(out, "operations", QUEUE_OPERATIONS);
        write_measurement(out, "a", "Linear queue (shift items when falsely full)", &a);
        write_measurement(out, "b", "Circular queue", &b);
        json_key_int(out, "compactions", compactions);
        json_key_bool(out, "sameAnswers", a.result == b.result);
    }
    pitiq_free(c);
    return ok;
}

/* ------------------------------------------------------------------ */

bool bench_run(BenchCase which, int32_t size_index, const BenchOptions *options, JsonWriter *out)
{
    if (which < 0 || which >= BENCH_CASE_COUNT || size_index < 0 || size_index >= bench_size_count(which, options->quick)) {
        return false;
    }
    int32_t n = bench_size(which, size_index, options->quick);
    int64_t live_before = pitiq_live_allocations();
    json_begin_object(out);
    json_key_string(out, "case", bench_case_key(which));
    json_key_int(out, "size", n);
    json_key_int(out, "samples", options->samples);
    json_key_int(out, "warmups", options->warmups);
    bool ok = false;
    switch (which) {
    case BENCH_LOOKUP:   ok = bench_lookup(n, options, out); break;
    case BENCH_EVENTS:   ok = bench_events(n, options, out); break;
    case BENCH_TREES:    ok = bench_trees(n, options, out); break;
    case BENCH_SORT:     ok = bench_sort(n, options, out); break;
    case BENCH_STRATEGY: ok = bench_strategy(n, options, out); break;
    case BENCH_QUEUES:   ok = bench_queues(n, options, out); break;
    }
    json_key_bool(out, "ok", ok);
    json_key_int(out, "leakedAllocations", pitiq_live_allocations() - live_before);
    json_end_object(out);
    (void)total_ops;
    return ok;
}

void bench_describe(JsonWriter *out, bool quick)
{
    static const char *const TITLES[BENCH_CASE_COUNT] = {
        "Driver lookup: linked list vs hash table",
        "Next race event: linear scan vs binary heap",
        "Lap-time index: BST vs AVL tree",
        "Sorting: bubble sort vs heap sort",
        "Pit strategy: fixed rule vs tree search",
        "Rolling buffer: linear queue vs circular queue",
    };
    static const char *const COMPLEXITY[BENCH_CASE_COUNT][2] = {
        {"O(n) per lookup", "O(1) expected per lookup"},
        {"O(n) per event", "O(log n) per event"},
        {"O(h) per search, h = n here", "O(log n) per search"},
        {"O(n^2)", "O(n log n)"},
        {"O(1): evaluates one plan", "O(b^d) worst case, bounded by the node budget"},
        {"O(1) amortised plus O(n) compactions", "O(1) per operation"},
    };
    static const char *const SIZE_LABEL[BENCH_CASE_COUNT] = {
        "drivers in the table", "pending events", "lap records", "items", "circuit", "queue capacity",
    };
    json_begin_array(out);
    for (int32_t c = 0; c < BENCH_CASE_COUNT; c++) {
        json_begin_object(out);
        json_key_string(out, "key", bench_case_key((BenchCase)c));
        json_key_string(out, "title", TITLES[c]);
        json_key_string(out, "complexityA", COMPLEXITY[c][0]);
        json_key_string(out, "complexityB", COMPLEXITY[c][1]);
        json_key_string(out, "sizeLabel", SIZE_LABEL[c]);
        json_key(out, "sizes");
        json_begin_array(out);
        for (int32_t s = 0; s < bench_size_count((BenchCase)c, quick); s++) {
            json_int(out, bench_size((BenchCase)c, s, quick));
        }
        json_end_array(out);
        json_end_object(out);
    }
    json_end_array(out);
}
