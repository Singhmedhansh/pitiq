/*
 * pitiq_api.c — the C functions exported to JavaScript (WebAssembly build only).
 *
 * Conventions:
 *   - Functions that return text return a pointer to a NUL-terminated JSON
 *     string inside WebAssembly memory; api_result_length() gives its length.
 *     The string stays valid until the next API call that returns text.
 *   - The race frame is returned as a pointer to a fixed-layout C struct
 *     (ApiFrame) that JavaScript reads with a DataView. The layout is pinned
 *     by _Static_assert below and mirrored in web/src/engine/layout.ts.
 *   - Times cross the boundary as doubles holding whole microseconds
 *     (exact up to 2^53 us, about 285 years). The engine itself stays integer.
 *   - Ownership: JavaScript owns only buffers it got from api_alloc and must
 *     return them with api_free. Races, searches and editors are owned by
 *     the engine and freed with the matching *_destroy / *_end call.
 */
#include "pitiq/bench/benchmarks.h"
#include "pitiq/core/clock.h"
#include "pitiq/core/memory.h"
#include "pitiq/dsa/graph_search.h"
#include "pitiq/dsa/traversal.h"
#include "pitiq/sim/lab_demos.h"
#include "pitiq/sim/race_engine.h"
#include "pitiq/strategy/strategy_editor.h"
#include "pitiq/strategy/strategy_search.h"
#include "source_hashes.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define EXPORT(name) __attribute__((export_name(name)))

/* ---------------- binary race frame ---------------- */

typedef struct ApiFrameHeader {
    int64_t clock_us;
    int64_t next_event_us;
    int64_t events_processed;
    int32_t leader_laps;
    int32_t total_laps;
    int32_t weather;
    int32_t neutral;
    int32_t car_count;
    int32_t finished;
    int32_t chequered;
    int32_t log_count;
} ApiFrameHeader;

typedef struct ApiFrameCar {
    int32_t id;
    int32_t position;
    int32_t status;
    int32_t laps_completed;
    int32_t sector_index;
    int32_t compound;
    int32_t tyre_age;
    int32_t in_pit_lane;
    int32_t pit_stops;
    int32_t laps_down;
    int64_t sector_start_us;
    int64_t sector_end_us;
    int64_t gap_us;
    int64_t interval_us;
    int64_t last_lap_us;
    int64_t best_lap_us;
} ApiFrameCar;

typedef struct ApiFrame {
    ApiFrameHeader header;
    ApiFrameCar    cars[MAX_CARS];   /* in classification order */
} ApiFrame;

_Static_assert(offsetof(ApiFrameHeader, clock_us) == 0, "layout");
_Static_assert(offsetof(ApiFrameHeader, next_event_us) == 8, "layout");
_Static_assert(offsetof(ApiFrameHeader, events_processed) == 16, "layout");
_Static_assert(offsetof(ApiFrameHeader, leader_laps) == 24, "layout");
_Static_assert(offsetof(ApiFrameHeader, log_count) == 52, "layout");
_Static_assert(sizeof(ApiFrameHeader) == 56, "layout");
_Static_assert(offsetof(ApiFrameCar, laps_down) == 36, "layout");
_Static_assert(offsetof(ApiFrameCar, sector_start_us) == 40, "layout");
_Static_assert(offsetof(ApiFrameCar, best_lap_us) == 80, "layout");
_Static_assert(sizeof(ApiFrameCar) == 88, "layout");
_Static_assert(offsetof(ApiFrame, cars) == 56, "layout");

static ApiFrame frame;
static JsonWriter result;
static bool result_ready = false;

static JsonWriter *begin_result(void)
{
    if (!result_ready) {
        result_ready = json_init(&result);
    }
    json_clear(&result);
    return &result;
}

static const char OUT_OF_MEMORY[] = "{\"error\":\"out of memory\"}";

static const char *finish_result(void)
{
    return result.failed ? OUT_OF_MEMORY : result.text;
}

/* Length of the text the last call returned (the fallback message too). */
EXPORT("api_result_length") int32_t api_result_length(void)
{
    if (!result_ready) {
        return 0;
    }
    return result.failed ? (int32_t)(sizeof OUT_OF_MEMORY - 1) : (int32_t)result.length;
}
EXPORT("api_alloc") void *api_alloc(int32_t bytes) { return pitiq_malloc((size_t)bytes); }
EXPORT("api_free") void api_free(void *pointer) { pitiq_free(pointer); }
EXPORT("api_version") int32_t api_version(void) { return 1; }
EXPORT("api_live_allocations") double api_live_allocations(void) { return (double)pitiq_live_allocations(); }
EXPORT("api_clock_ms") double api_clock_ms(void) { return (double)pitiq_clock_ns() / 1e6; }

EXPORT("api_layout_json")
const char *api_layout_json(void)
{
    JsonWriter *out = begin_result();
    json_begin_object(out);
    json_key_int(out, "headerSize", (int64_t)sizeof(ApiFrameHeader));
    json_key_int(out, "carSize", (int64_t)sizeof(ApiFrameCar));
    json_key_int(out, "carsOffset", (int64_t)offsetof(ApiFrame, cars));
    json_key_int(out, "maxCars", MAX_CARS);
    json_key_int(out, "frameSize", (int64_t)sizeof(ApiFrame));
    json_key_int(out, "clockUs", (int64_t)offsetof(ApiFrameHeader, clock_us));
    json_key_int(out, "leaderLaps", (int64_t)offsetof(ApiFrameHeader, leader_laps));
    json_key_int(out, "logCount", (int64_t)offsetof(ApiFrameHeader, log_count));
    json_key_int(out, "sectorStartUs", (int64_t)offsetof(ApiFrameCar, sector_start_us));
    json_key_int(out, "bestLapUs", (int64_t)offsetof(ApiFrameCar, best_lap_us));
    json_end_object(out);
    return finish_result();
}

EXPORT("api_source_hashes_json")
const char *api_source_hashes_json(void)
{
    JsonWriter *out = begin_result();
    json_begin_object(out);
    for (int32_t i = 0; i < SOURCE_HASH_COUNT; i++) {
        json_key_string(out, SOURCE_HASHES[i].file, SOURCE_HASHES[i].sha256);
    }
    json_key_string(out, "(headers and API)", PITIQ_BUILD_FINGERPRINT);
    json_end_object(out);
    return finish_result();
}

/* ---------------- circuits ---------------- */

EXPORT("api_circuit_json")
const char *api_circuit_json(int32_t circuit_id)
{
    const CircuitSpec *spec = circuit_spec(circuit_id);
    Circuit circuit;
    JsonWriter *out = begin_result();
    if (spec == NULL || !circuit_build(&circuit, spec)) {
        json_null(out);
        return finish_result();
    }
    circuit_to_json(&circuit, out);
    circuit_destroy(&circuit);
    return finish_result();
}

EXPORT("api_graph_search_json")
const char *api_graph_search_json(int32_t circuit_id, int32_t start, int32_t breadth_first, int32_t use_matrix)
{
    const CircuitSpec *spec = circuit_spec(circuit_id);
    Circuit circuit;
    SearchResult search;
    JsonWriter *out = begin_result();
    if (spec == NULL || !circuit_build(&circuit, spec)) {
        json_null(out);
        return finish_result();
    }
    if (search_result_create(&search, circuit.graph.vertex_count)) {
        bool ok;
        if (use_matrix) {
            ok = breadth_first ? graph_bfs_matrix(&circuit.matrix, start, &search) : graph_dfs_matrix(&circuit.matrix, start, &search);
        } else {
            ok = breadth_first ? graph_bfs_list(&circuit.graph, start, &search) : graph_dfs_list(&circuit.graph, start, &search);
        }
        if (ok) {
            json_begin_object(out);
            json_key_string(out, "algorithm", breadth_first ? "bfs" : "dfs");
            json_key_string(out, "representation", use_matrix ? "matrix" : "list");
            json_key_int(out, "start", start);
            json_key(out, "result");
            search_result_to_json(&search, out);
            json_key_bool(out, "pitExitReachableFromPitEntry",
                          graph_reachable(&circuit.graph, circuit.pit_entry_vertex, circuit.pit_exit_vertex));
            json_end_object(out);
        } else {
            json_null(out);
        }
        search_result_destroy(&search);
    } else {
        json_null(out);
    }
    circuit_destroy(&circuit);
    return finish_result();
}

/* ---------------- race ---------------- */

EXPORT("api_race_create")
Race *api_race_create(double seed, int32_t circuit_id, int32_t laps, int32_t cars, int32_t flags, int32_t strategy_step)
{
    RaceConfig config = race_default_config();
    config.seed = (uint64_t)seed;
    config.circuit_id = circuit_id;
    config.laps = laps;
    config.car_count = cars;
    config.incidents = (flags & 1) != 0;
    config.weather_changes = (flags & 2) != 0;
    config.retirements = (flags & 4) != 0;
    if (strategy_step > 0) {
        config.strategy_lap_step = strategy_step;
    }
    return race_create(&config);
}

EXPORT("api_race_destroy") void api_race_destroy(Race *race) { race_destroy(race); }
EXPORT("api_race_step_events") int32_t api_race_step_events(Race *race, int32_t count) { return race_step_events(race, count); }
EXPORT("api_race_advance_to") int32_t api_race_advance_to(Race *race, double time_us) { return race_advance_to(race, (int64_t)time_us); }
EXPORT("api_race_advance_laps") int32_t api_race_advance_laps(Race *race, int32_t laps) { return race_advance_laps(race, laps); }
EXPORT("api_race_run_to_finish") int32_t api_race_run_to_finish(Race *race) { return race_run_to_finish(race); }
EXPORT("api_race_events_processed") double api_race_events_processed(Race *race) { return (double)race->events_processed; }

EXPORT("api_race_replay_to")
int32_t api_race_replay_to(Race *race, double events_processed)
{
    /* Used by the strategy worker to reach exactly the same state as the
       simulation worker: same seed + same number of events = same race. */
    int64_t target = (int64_t)events_processed;
    int32_t done = 0;
    while (race->events_processed < target && race_step_events(race, 1) == 1) {
        done++;
    }
    return done;
}

EXPORT("api_race_force")
int32_t api_race_force(Race *race, int32_t kind, int32_t car_id)
{
    switch (kind) {
    case 0: return race_force_safety_car(race);
    case 1: return race_force_vsc(race);
    case 2: return race_force_rain(race);
    case 3: return race_force_retirement(race, car_id);
    default: return 0;
    }
}

EXPORT("api_race_frame")
const ApiFrame *api_race_frame(Race *race)
{
    ApiFrameHeader *h = &frame.header;
    h->clock_us = race->clock_us;
    h->next_event_us = race_next_event_time(race);
    h->events_processed = race->events_processed;
    h->leader_laps = race->leader_laps;
    h->total_laps = race->config.laps;
    h->weather = (int32_t)race->weather;
    h->neutral = (int32_t)race->neutral;
    h->car_count = race->car_count;
    h->finished = race->finished;
    h->chequered = race->chequered;
    h->log_count = race->log_count;
    int32_t slot = 0;
    const Driver *order[MAX_CARS];
    for (const DListNode *node = race->standings.head; node != NULL; node = node->next) {
        order[slot++] = node->driver;
    }
    for (int32_t i = race->retired_count - 1; i >= 0; i--) {
        order[slot++] = &race->drivers[race->retired_order[i]];
    }
    for (int32_t i = 0; i < slot; i++) {
        const Driver *d = order[i];
        ApiFrameCar *car = &frame.cars[i];
        car->id = d->id;
        car->position = i + 1;
        car->status = (int32_t)d->status;
        car->laps_completed = d->laps_completed;
        car->sector_index = d->sector_index;
        car->compound = (int32_t)d->tyre.compound;
        car->tyre_age = d->tyre.age_laps;
        car->in_pit_lane = d->in_pit_lane;
        car->pit_stops = d->pit_history.size;
        car->laps_down = race_laps_down(race, d);
        car->sector_start_us = d->sector_start_us;
        car->sector_end_us = d->sector_end_us;
        car->gap_us = race_gap_to_leader_us(race, d);
        car->interval_us = race_interval_us(race, d);
        car->last_lap_us = d->last_lap_us;
        car->best_lap_us = d->best_lap_us;
    }
    return &frame;
}

EXPORT("api_race_config_json")
const char *api_race_config_json(Race *race)
{
    JsonWriter *out = begin_result();
    race_config_to_json(race, out);
    return finish_result();
}

EXPORT("api_race_state_json")
const char *api_race_state_json(Race *race)
{
    JsonWriter *out = begin_result();
    race_state_to_json(race, out);
    return finish_result();
}

EXPORT("api_race_log_json")
const char *api_race_log_json(Race *race, int32_t from_index, int32_t max_entries)
{
    JsonWriter *out = begin_result();
    race_log_to_json(race, out, from_index, max_entries);
    return finish_result();
}

EXPORT("api_race_driver_json")
const char *api_race_driver_json(Race *race, int32_t car_id)
{
    JsonWriter *out = begin_result();
    if (car_id < 0 || car_id >= race->car_count) {
        json_null(out);
    } else {
        race_driver_to_json(race, &race->drivers[car_id], out, true);
    }
    return finish_result();
}

EXPORT("api_race_drain_outbox")
int32_t api_race_drain_outbox(Race *race)
{
    int32_t indices[64];
    int32_t total = 0;
    int32_t drained;
    while ((drained = race_drain_outbox(race, indices, 64)) > 0) {
        total += drained;
    }
    return total;
}

/* ---------------- live data structures (DSA Laboratory) ---------------- */

enum {
    LIVE_STANDINGS = 0, LIVE_PIT_HISTORY = 1, LIVE_SECTORS = 2, LIVE_TELEMETRY = 3, LIVE_EVENTS = 4,
    LIVE_POOL = 5, LIVE_BST = 6, LIVE_AVL = 7, LIVE_DRIVER_HASH = 8, LIVE_TEAM_HASH = 9, LIVE_GRAPH = 10,
    LIVE_MATRIX = 11, LIVE_OUTBOX = 12
};

static void write_pool(const Race *race, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "fixed_pool");
    json_key_int(out, "capacity", EVENT_POOL_CAPACITY);
    json_key_int(out, "used", race->event_pool.used);
    json_key_int(out, "peak", race->event_pool.peak_used);
    json_key_int(out, "firstFree", race->event_pool.first_free);
    json_key(out, "inUse");
    json_begin_array(out);
    for (int32_t i = 0; i < EVENT_POOL_CAPACITY; i++) {
        json_bool(out, race->event_pool.in_use[i]);
    }
    json_end_array(out);
    json_key_int(out, "liveAllocations", pitiq_live_allocations());
    json_key_int(out, "totalAllocations", pitiq_total_allocations());
    json_end_object(out);
}

static void write_counters(JsonWriter *out, const OpCounters *c)
{
    json_begin_object(out);
    json_key_int(out, "comparisons", c->comparisons);
    json_key_int(out, "pointerWrites", c->pointer_writes);
    json_key_int(out, "elementMoves", c->element_moves);
    json_key_int(out, "nodeVisits", c->node_visits);
    json_key_int(out, "allocations", c->allocations);
    json_key_int(out, "frees", c->frees);
    json_key_int(out, "probes", c->probes);
    json_key_int(out, "rotations", c->rotations);
    json_end_object(out);
}

EXPORT("api_race_structure_json")
const char *api_race_structure_json(Race *race, int32_t which, int32_t car_id)
{
    JsonWriter *out = begin_result();
    const Driver *driver = (car_id >= 0 && car_id < race->car_count) ? &race->drivers[car_id] : &race->drivers[0];
    json_begin_object(out);
    json_key(out, "state");
    switch (which) {
    case LIVE_STANDINGS:   dlist_to_json(&race->standings, out); break;
    case LIVE_PIT_HISTORY: slist_to_json(&driver->pit_history, out); break;
    case LIVE_SECTORS:     clist_to_json(&race->circuit.sectors, out); break;
    case LIVE_TELEMETRY:   circular_queue_to_json(&driver->telemetry, out); break;
    case LIVE_EVENTS:      binary_heap_to_json(&race->events.heap, out); break;
    case LIVE_POOL:        write_pool(race, out); break;
    case LIVE_BST:         bst_to_json(&race->lap_bst, out, 127); break;
    case LIVE_AVL:         avl_to_json(&race->lap_avl, out, 127); break;
    case LIVE_DRIVER_HASH: chained_hash_to_json(&race->driver_index, out); break;
    case LIVE_TEAM_HASH:   open_hash_to_json(&race->team_index, out); break;
    case LIVE_GRAPH:       graph_list_to_json(&race->circuit.graph, out); break;
    case LIVE_MATRIX:      graph_matrix_to_json(&race->circuit.matrix, out); break;
    case LIVE_OUTBOX:      simple_queue_to_json(&race->outbox, out); break;
    default:               json_null(out); break;
    }
    json_key(out, "counters");
    switch (which) {
    case LIVE_STANDINGS:   write_counters(out, &race->standings.counters); break;
    case LIVE_PIT_HISTORY: write_counters(out, &driver->pit_history.counters); break;
    case LIVE_SECTORS:     write_counters(out, &race->circuit.sectors.counters); break;
    case LIVE_TELEMETRY:   write_counters(out, &driver->telemetry.counters); break;
    case LIVE_EVENTS:      write_counters(out, &race->events.heap.counters); break;
    case LIVE_BST:         write_counters(out, &race->lap_bst.counters); break;
    case LIVE_AVL:         write_counters(out, &race->lap_avl.counters); break;
    case LIVE_DRIVER_HASH: write_counters(out, &race->driver_index.counters); break;
    case LIVE_TEAM_HASH:   write_counters(out, &race->team_index.counters); break;
    case LIVE_GRAPH:       write_counters(out, &race->circuit.graph.counters); break;
    case LIVE_MATRIX:      write_counters(out, &race->circuit.matrix.counters); break;
    case LIVE_OUTBOX:      write_counters(out, &race->outbox.counters); break;
    default:               json_null(out); break;
    }
    json_key_int(out, "clockUs", race->clock_us);
    json_key_int(out, "eventsProcessed", race->events_processed);
    json_end_object(out);
    return finish_result();
}

/* Live tracing: attach a Trace to one structure of the running race; it is
   detached automatically after the next event that changes it. */
static Trace live_trace;
static bool live_trace_ready = false;

EXPORT("api_race_arm_trace")
int32_t api_race_arm_trace(Race *race, int32_t which, int32_t car_id)
{
    /* Detach the previous trace from EVERY structure before destroying it:
       a structure left pointing at it would record into freed memory, or
       into the next capture under the wrong structure. Arming an unknown
       structure (which < 0) therefore simply disarms. */
    race_detach_traces(race);
    if (live_trace_ready) {
        trace_destroy(&live_trace);
        live_trace_ready = false;
    }
    Driver *driver = (car_id >= 0 && car_id < race->car_count) ? &race->drivers[car_id] : &race->drivers[0];
    switch (which) {
    case LIVE_STANDINGS:
        trace_init(&live_trace, dlist_snapshot, &race->standings, 200);
        race->standings.trace = &live_trace;
        break;
    case LIVE_PIT_HISTORY:
        trace_init(&live_trace, slist_snapshot, &driver->pit_history, 200);
        driver->pit_history.trace = &live_trace;
        break;
    case LIVE_TELEMETRY:
        trace_init(&live_trace, circular_queue_snapshot, &driver->telemetry, 200);
        driver->telemetry.trace = &live_trace;
        break;
    case LIVE_EVENTS:
        trace_init(&live_trace, binary_heap_snapshot, &race->events.heap, 200);
        race->events.heap.trace = &live_trace;
        break;
    case LIVE_BST:
        trace_init(&live_trace, bst_snapshot, &race->lap_bst, 200);
        race->lap_bst.trace = &live_trace;
        break;
    case LIVE_AVL:
        trace_init(&live_trace, avl_snapshot, &race->lap_avl, 200);
        race->lap_avl.trace = &live_trace;
        break;
    default:
        return 0;
    }
    live_trace_ready = true;
    race->armed_trace = &live_trace;
    return 1;
}

EXPORT("api_race_trace_json")
const char *api_race_trace_json(Race *race)
{
    JsonWriter *out = begin_result();
    json_begin_object(out);
    json_key_bool(out, "captured", live_trace_ready && live_trace.count > 0 && race->armed_trace == NULL);
    json_key_string(out, "source", "live race");
    json_key_int(out, "clockUs", race->clock_us);
    json_key(out, "trace");
    if (live_trace_ready) {
        trace_to_json(&live_trace, out);
    } else {
        json_null(out);
    }
    json_end_object(out);
    return finish_result();
}

EXPORT("api_race_traversal_json")
const char *api_race_traversal_json(Race *race, int32_t tree, int32_t order)
{
    int32_t *ids = pitiq_malloc(sizeof(int32_t) * 4096);
    JsonWriter *out = begin_result();
    if (ids == NULL) {
        json_null(out);
        return finish_result();
    }
    OpCounters counters;
    counters_reset(&counters);
    int32_t count = tree == 0 ? bst_traverse(&race->lap_bst, (TraversalOrder)order, ids, 4096, &counters)
                              : avl_traverse(&race->lap_avl, (TraversalOrder)order, ids, 4096, &counters);
    json_begin_object(out);
    json_key_string(out, "order", traversal_order_name((TraversalOrder)order));
    json_key(out, "ids");
    json_begin_array(out);
    for (int32_t i = 0; i < count; i++) {
        json_int(out, ids[i]);
    }
    json_end_array(out);
    json_key_int(out, "visits", counters.node_visits);
    json_end_object(out);
    pitiq_free(ids);
    return finish_result();
}

EXPORT("api_lab_demo_json")
const char *api_lab_demo_json(Race *race, const char *scenario)
{
    JsonWriter *out = begin_result();
    if (!lab_demo_run(scenario, race, out)) {
        json_clear(out);
        json_null(out);
    }
    return finish_result();
}

EXPORT("api_lab_demo_list_json")
const char *api_lab_demo_list_json(void)
{
    JsonWriter *out = begin_result();
    lab_demo_list(out);
    return finish_result();
}

/* ---------------- strategy ---------------- */

EXPORT("api_strategy_begin")
StrategySearch *api_strategy_begin(Race *race, int32_t car_id, int32_t max_stops, int32_t lap_step, int32_t top_k,
                                   double budget, int32_t display_nodes, int32_t use_bound)
{
    if (car_id < 0 || car_id >= race->car_count) {
        return NULL;
    }
    StrategyInput input = race_strategy_input(race, &race->drivers[car_id]);
    input.max_stops = max_stops;
    input.lap_step = lap_step;
    input.top_k = top_k;
    input.node_budget = (int64_t)budget;
    input.display_max_nodes = display_nodes;
    input.use_bound = use_bound != 0;
    StrategySearch *search = pitiq_malloc(sizeof *search);
    if (search == NULL) {
        return NULL;
    }
    if (!strategy_search_begin(search, &input)) {
        pitiq_free(search);
        return NULL;
    }
    return search;
}

EXPORT("api_strategy_step") int32_t api_strategy_step(StrategySearch *search, int32_t max_nodes) { return (int32_t)strategy_search_step(search, max_nodes); }

EXPORT("api_strategy_json")
const char *api_strategy_json(StrategySearch *search, int32_t include_tree)
{
    JsonWriter *out = begin_result();
    strategy_search_to_json(search, out, include_tree != 0);
    return finish_result();
}

EXPORT("api_strategy_end")
void api_strategy_end(StrategySearch *search)
{
    if (search != NULL) {
        strategy_search_end(search);
        pitiq_free(search);
    }
}

EXPORT("api_strategy_tree_traversal_json")
const char *api_strategy_tree_traversal_json(StrategySearch *search, int32_t order)
{
    int32_t *ids = pitiq_malloc(sizeof(int32_t) * 2048);
    JsonWriter *out = begin_result();
    if (ids == NULL) {
        json_null(out);
        return finish_result();
    }
    int32_t count = nary_traverse(&search->tree, (TraversalOrder)order, ids, 2048, NULL);
    json_begin_object(out);
    json_key_string(out, "order", traversal_order_name((TraversalOrder)order));
    json_key(out, "ids");
    json_begin_array(out);
    for (int32_t i = 0; i < count; i++) {
        json_int(out, ids[i]);
    }
    json_end_array(out);
    json_end_object(out);
    pitiq_free(ids);
    return finish_result();
}

/* Plans are passed as compound/end-lap pairs: [c0, e0, c1, e1, ...] in an int32 buffer. */
static bool read_plan(const Race *race, int32_t car_id, const int32_t *pairs, int32_t stint_count, StrategyPlan *plan)
{
    if (car_id < 0 || car_id >= race->car_count || stint_count < 1 || stint_count > MAX_STINTS) {
        return false;
    }
    const Driver *driver = &race->drivers[car_id];
    *plan = strategy_plan_empty(driver->laps_completed, driver->tyre.age_laps);
    if (driver->laps_completed == 0 && race->clock_us == 0) {
        plan->start_tyre_age = 0;
    }
    for (int32_t i = 0; i < stint_count; i++) {
        if (pairs[2 * i] < 0 || pairs[2 * i] >= COMPOUND_COUNT) {
            return false;
        }
        strategy_plan_add_stint(plan, (Compound)pairs[2 * i], pairs[2 * i + 1]);
    }
    return true;
}

EXPORT("api_strategy_evaluate_json")
const char *api_strategy_evaluate_json(Race *race, int32_t car_id, const int32_t *pairs, int32_t stint_count)
{
    JsonWriter *out = begin_result();
    StrategyPlan plan;
    if (!read_plan(race, car_id, pairs, stint_count, &plan)) {
        json_null(out);
        return finish_result();
    }
    StrategyInput input = race_strategy_input(race, &race->drivers[car_id]);
    if (input.choose_start_compound) {
        input.current_compound = plan.stints[0].compound;
    }
    RejectReason reason = REJECT_NONE;
    int64_t time = strategy_evaluate_plan(&input, &plan, &reason);
    json_begin_object(out);
    json_key_bool(out, "valid", time >= 0);
    json_key_int(out, "predictedUs", time);
    json_key_string(out, "reason", reject_reason_name(reason));
    json_end_object(out);
    return finish_result();
}

EXPORT("api_race_apply_plan")
int32_t api_race_apply_plan(Race *race, int32_t car_id, const int32_t *pairs, int32_t stint_count)
{
    StrategyPlan plan;
    return read_plan(race, car_id, pairs, stint_count, &plan) && race_set_plan(race, car_id, &plan);
}

/* ---------------- undo / redo editor ---------------- */

EXPORT("api_editor_create")
StrategyEditor *api_editor_create(void)
{
    StrategyEditor *editor = pitiq_malloc(sizeof *editor);
    StrategyPlan empty = strategy_plan_empty(0, 0);
    if (editor == NULL) {
        return NULL;
    }
    if (!strategy_editor_create(editor, empty)) {
        pitiq_free(editor);
        return NULL;
    }
    return editor;
}

EXPORT("api_editor_destroy")
void api_editor_destroy(StrategyEditor *editor)
{
    if (editor != NULL) {
        strategy_editor_destroy(editor);
        pitiq_free(editor);
    }
}

EXPORT("api_editor_apply")
int32_t api_editor_apply(StrategyEditor *editor, int32_t start_lap, int32_t start_age, const int32_t *pairs, int32_t stint_count)
{
    if (stint_count < 1 || stint_count > MAX_STINTS) {
        return 0;
    }
    StrategyPlan plan = strategy_plan_empty(start_lap, start_age);
    for (int32_t i = 0; i < stint_count; i++) {
        strategy_plan_add_stint(&plan, (Compound)pairs[2 * i], pairs[2 * i + 1]);
    }
    return strategy_editor_apply(editor, plan);
}

/* Starts a fresh history whose current plan is the given one (nothing to undo yet). */
EXPORT("api_editor_reset")
int32_t api_editor_reset(StrategyEditor *editor, int32_t start_lap, int32_t start_age, const int32_t *pairs, int32_t stint_count)
{
    if (stint_count < 1 || stint_count > MAX_STINTS) {
        return 0;
    }
    StrategyPlan plan = strategy_plan_empty(start_lap, start_age);
    for (int32_t i = 0; i < stint_count; i++) {
        strategy_plan_add_stint(&plan, (Compound)pairs[2 * i], pairs[2 * i + 1]);
    }
    strategy_editor_destroy(editor);
    return strategy_editor_create(editor, plan);
}

EXPORT("api_editor_undo") int32_t api_editor_undo(StrategyEditor *editor) { return strategy_editor_undo(editor); }
EXPORT("api_editor_redo") int32_t api_editor_redo(StrategyEditor *editor) { return strategy_editor_redo(editor); }

EXPORT("api_editor_json")
const char *api_editor_json(StrategyEditor *editor)
{
    JsonWriter *out = begin_result();
    strategy_editor_to_json(editor, out);
    return finish_result();
}

/* ---------------- benchmarks ---------------- */

EXPORT("api_bench_describe_json")
const char *api_bench_describe_json(int32_t quick)
{
    JsonWriter *out = begin_result();
    bench_describe(out, quick != 0);
    return finish_result();
}

EXPORT("api_bench_run_json")
const char *api_bench_run_json(int32_t which, int32_t size_index, int32_t samples, int32_t warmups,
                               double min_sample_ms, int32_t quick)
{
    BenchOptions options = bench_default_options();
    options.samples = samples;
    options.warmups = warmups;
    options.min_sample_ns = (int64_t)(min_sample_ms * 1e6);
    options.quick = quick != 0;
    JsonWriter *out = begin_result();
    if (!bench_run((BenchCase)which, size_index, &options, out)) {
        json_clear(out);
        json_null(out);
    }
    return finish_result();
}

EXPORT("api_timer_resolution_ns") double api_timer_resolution_ns(void) { return (double)bench_timer_resolution_ns(); }

/* All laps of one driver, read from the AVL lap index by an in-order traversal
   (so they come out fastest first; the page re-orders them by lap number). */
static void collect_driver_laps(const AvlNode *node, int32_t car_id, JsonWriter *out)
{
    if (node == NULL) {
        return;
    }
    collect_driver_laps(node->left, car_id, out);
    if (node->record.driver_id == car_id) {
        json_begin_array(out);
        json_int(out, node->record.lap);
        json_int(out, node->record.lap_time_us);
        json_end_array(out);
    }
    collect_driver_laps(node->right, car_id, out);
}

EXPORT("api_race_driver_laps_json")
const char *api_race_driver_laps_json(Race *race, int32_t car_id)
{
    JsonWriter *out = begin_result();
    json_begin_array(out);
    collect_driver_laps(race->lap_avl.root, car_id, out);
    json_end_array(out);
    return finish_result();
}
