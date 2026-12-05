#include "pitiq/sim/race_engine.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/sort.h"
#include "pitiq/model/lookup_tables.h"
#include "pitiq/model/tyre_model.h"

#include <stddef.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* 2026 F1 grid snapshot, 2026-12-05. Names and race numbers are real;
 * all pace, skill and consistency parameters are synthetic, not ratings.
 * Sources: https://www.formula1.com/en/drivers
 * and the 2026 Brazilian Grand Prix starting grid for CAM (#51). */
typedef struct TeamData {
    const char *code;
    const char *name;
    const char *colour;
    int64_t     car_offset_us;
} TeamData;

typedef struct DriverData {
    const char *code;
    const char *name;
    int32_t     number;
    int32_t     team;
    int64_t     skill_us;
} DriverData;

/* Distinct team hues; driver codes also identify every marker. */
static const TeamData TEAMS[TEAM_COUNT] = {
    {"RBR", "Red Bull Racing", "#3671C6", 0},
    {"MCL", "McLaren", "#FF8000", 120000},
    {"FER", "Ferrari", "#E80020", 220000},
    {"MER", "Mercedes", "#00A19B", 330000},
    {"AMR", "Aston Martin", "#229971", 430000},
    {"WIL", "Williams", "#1868DB", 520000},
    {"ALP", "Alpine", "#D75A9C", 610000},
    {"RB", "Racing Bulls", "#6692FF", 700000},
    {"HAS", "Haas F1 Team", "#737780", 790000},
    {"AUD", "Audi", "#A62D4E", 880000},
    {"CAD", "Cadillac", "#343C47", 960000},
};

/* One driver per team first, then teammates: smaller custom grids spread
 * across teams. Internal IDs remain dense, unrelated to race numbers. */
static const DriverData DRIVERS[MAX_CARS] = {
    {"VER", "Max Verstappen", 3, 0, -150000},
    {"NOR", "Lando Norris", 1, 1, -120000},
    {"LEC", "Charles Leclerc", 16, 2, -100000},
    {"RUS", "George Russell", 63, 3, -80000},
    {"ALO", "Fernando Alonso", 14, 4, -110000},
    {"SAI", "Carlos Sainz", 55, 5, -60000},
    {"GAS", "Pierre Gasly", 10, 6, -90000},
    {"LAW", "Liam Lawson", 30, 7, -70000},
    {"BEA", "Oliver Bearman", 87, 8, -50000},
    {"HUL", "Nico Hulkenberg", 27, 9, -40000},
    {"PER", "Sergio Perez", 11, 10, -30000},
    {"HAD", "Isack Hadjar", 6, 0, -60000},
    {"PIA", "Oscar Piastri", 81, 1, -30000},
    {"HAM", "Lewis Hamilton", 44, 2, -20000},
    {"ANT", "Kimi Antonelli", 12, 3, 0},
    {"STR", "Lance Stroll", 18, 4, 10000},
    {"ALB", "Alex Albon", 23, 5, 20000},
    {"COL", "Franco Colapinto", 43, 6, 30000},
    {"LIN", "Arvid Lindblad", 41, 7, 40000},
    {"CAM", "Rafael Camara", 51, 8, 50000},
    {"BOR", "Gabriel Bortoleto", 5, 9, 60000},
    {"BOT", "Valtteri Bottas", 77, 10, 70000},
};

#define START_PENALTY_US 2500000      /* standing start, lap 1 */
#define GRID_STAGGER_US 200000        /* time between grid slots */
#define DIRTY_AIR_RANGE_US 1200000
#define DIRTY_AIR_MAX_US 150000
#define ATTEMPT_RANGE_US 200000       /* catching within this of the car ahead = an attempt */
#define PASSER_COST_US 100000
#define HELD_UP_GAP_US 300000
#define SC_GAP_US 800000
#define SC_FACTOR_PERMILLE 1600
#define VSC_FACTOR_PERMILLE 1400
#define SC_PIT_PERMILLE 500
#define VSC_PIT_PERMILLE 650
#define INCIDENT_PER_10000 120        /* per leader lap */
#define SC_SHARE_PER_10000 4500
#define MECHANICAL_PER_10000 15       /* per car per lap */
#define WET_CONTACT_PER_10000 200
#define RETIREMENT_SC_PER_10000 3000

RaceConfig race_default_config(void)
{
    RaceConfig config;
    config.seed = 2026;
    config.circuit_id = 0;
    config.laps = 0;
    config.car_count = MAX_CARS;
    config.incidents = true;
    config.weather_changes = true;
    config.retirements = true;
    config.strategy_lap_step = 2;
    config.strategy_budget = 40000;
    return config;
}

const char *log_kind_name(LogKind kind)
{
    static const char *const NAMES[LOG_KIND_COUNT] = {
        "start", "overtake", "pit", "safety_car", "safety_car_in", "vsc", "vsc_end",
        "weather", "retirement", "fastest_lap", "strategy", "chequered", "finish",
    };
    return (kind >= 0 && kind < LOG_KIND_COUNT) ? NAMES[kind] : "unknown";
}

/* ------------------------------------------------------------------ */
/* Event log and outbox                                               */
/* ------------------------------------------------------------------ */

static uint32_t hash_mix(uint32_t hash, int64_t value)
{
    uint64_t bits = (uint64_t)value;
    for (int byte = 0; byte < 8; byte++) {
        hash ^= (uint32_t)((bits >> (8 * byte)) & 0xFFu);
        hash *= 16777619u;
    }
    return hash;
}

static void add_log(Race *race, LogKind kind, int32_t car, int32_t other, int32_t value, const HeapItem *cause)
{
    if (race->log_count == race->log_capacity) {
        int32_t bigger = race->log_capacity == 0 ? 256 : race->log_capacity * 2;
        LogEntry *grown = pitiq_realloc(race->log, sizeof(LogEntry) * (size_t)bigger);
        if (grown == NULL) {
            return;                              /* log is full; the race carries on */
        }
        race->log = grown;
        race->log_capacity = bigger;
    }
    LogEntry *entry = &race->log[race->log_count];
    entry->time_us = race->clock_us;
    entry->lap = race->leader_laps;
    entry->kind = kind;
    entry->car_id = car;
    entry->other_id = other;
    entry->value = value;
    entry->event_class = cause != NULL ? cause->secondary : -1;
    entry->sequence = cause != NULL ? cause->sequence : 0;
    race->log_hash = hash_mix(race->log_hash, entry->time_us);
    race->log_hash = hash_mix(race->log_hash, kind);
    race->log_hash = hash_mix(race->log_hash, car);
    race->log_hash = hash_mix(race->log_hash, other);
    race->log_hash = hash_mix(race->log_hash, value);
    if (!simple_queue_enqueue(&race->outbox, queue_item_value(race->log_count, race->clock_us))) {
        race->outbox_dropped++;                  /* nobody drained the outbox in time */
    }
    race->log_count++;
}

int32_t race_drain_outbox(Race *race, int32_t *out_log_indices, int32_t capacity)
{
    int32_t count = 0;
    QueueItem item;
    while (count < capacity && simple_queue_dequeue(&race->outbox, &item)) {
        out_log_indices[count] = item.value;
        count++;
    }
    return count;
}

/* ------------------------------------------------------------------ */
/* Scheduling                                                          */
/* ------------------------------------------------------------------ */

static bool schedule(Race *race, int64_t time_us, RaceEventType type, int32_t car,
                     RaceControlAction action, int32_t value)
{
    int32_t slot = fixed_pool_acquire(&race->event_pool);
    if (slot < 0) {
        return false;
    }
    RaceEvent *event = fixed_pool_get(&race->event_pool, slot);
    event->type = type;
    event->car_id = car;
    event->action = action;
    event->value = value;
    if (!priority_queue_push(&race->events, time_us, (int32_t)type, car, slot)) {
        fixed_pool_release(&race->event_pool, slot);
        return false;
    }
    return true;
}

static Driver *car_ahead(Race *race, const Driver *driver)
{
    DListNode *node = race->standing_node[driver->id];
    if (node == NULL || node->prev == NULL) {
        return NULL;
    }
    return node->prev->driver;
}

static int32_t sector_share_ppm(const Driver *driver)
{
    return driver->sector_node->sector.share_ppm;
}

static int64_t expected_lap_us(const Race *race, const Driver *driver)
{
    return lap_time_us(&race->model, driver->tyre.compound, driver->tyre.age_laps,
                       driver->laps_completed + 1, driver->skill_offset_us, race->weather);
}

/* @lab:begin race_sector_time */
/* Time for the sector the car is about to drive, before traffic. */
static int64_t natural_sector_us(Race *race, Driver *driver)
{
    int64_t share = sector_share_ppm(driver);
    int64_t lap = expected_lap_us(race, driver);
    int64_t sector = lap * share / 1000000;
    sector += gaussian_noise_us(&race->rng_pace, driver->consistency_us * share / 1000000);
    if (driver->laps_completed == 0 && driver->sector_index == 0) {
        sector += START_PENALTY_US;                /* standing start */
    }
    return sector;
}
/* @lab:end */

/* @lab:begin race_traffic */
/* Decides when the car reaches the end of its next sector, taking the car
   ahead in the standings into account (dirty air, overtaking, safety car). */
static int64_t arrival_with_traffic(Race *race, Driver *driver, int64_t now, int64_t sector_us)
{
    Driver *ahead = car_ahead(race, driver);
    int32_t boundary = driver->boundaries_crossed;
    bool same_sector = ahead != NULL && ahead->status == DRIVER_RUNNING
                    && ahead->boundaries_crossed == boundary && !ahead->in_pit_lane && !driver->in_pit_lane;

    if (race->neutral == NEUTRAL_SC) {
        /* Behind the safety car: drive at racing speed until you catch the
           queue, then follow 0.8 s behind the car in front. The queue leader
           drives at safety-car pace. */
        if (ahead == NULL) {
            return now + sector_us * SC_FACTOR_PERMILLE / 1000;
        }
        int64_t arrival = now + sector_us;
        if (same_sector && ahead->sector_end_us + SC_GAP_US > arrival) {
            arrival = ahead->sector_end_us + SC_GAP_US;
        }
        return arrival;
    }
    if (race->neutral == NEUTRAL_VSC) {
        int64_t arrival = now + sector_us * VSC_FACTOR_PERMILLE / 1000;
        if (same_sector && ahead->sector_end_us + HELD_UP_GAP_US > arrival) {
            arrival = ahead->sector_end_us + HELD_UP_GAP_US;    /* no overtaking under VSC */
        }
        return arrival;
    }
    if (ahead == NULL || ahead->status != DRIVER_RUNNING) {
        return now + sector_us;
    }

    /* Dirty air: losing time when close behind another car. */
    int32_t lead = ahead->boundaries_crossed - boundary;
    if (lead >= 0 && lead < 4) {
        int64_t gap = now - ahead->crossing_us[boundary % 4];
        if (gap >= 0 && gap < DIRTY_AIR_RANGE_US) {
            sector_us += DIRTY_AIR_MAX_US * (DIRTY_AIR_RANGE_US - gap) / DIRTY_AIR_RANGE_US;
        }
    }
    int64_t arrival = now + sector_us;
    if (!same_sector || arrival >= ahead->sector_end_us + ATTEMPT_RANGE_US) {
        return arrival;                            /* not close enough to attack */
    }

    /* Overtaking attempt: probability = sigmoid(6 x (pace advantage - difficulty)). */
    driver->overtake_attempts++;
    int64_t advantage = expected_lap_us(race, ahead) - expected_lap_us(race, driver);
    int64_t x = 6 * (advantage - race->circuit.spec->overtake_difficulty_us) / 31250;   /* units of 1/32 s */
    int32_t chance = sigmoid_per_10000(x);
    if ((int32_t)pcg32_below(&race->rng_overtake, 10000u) < chance) {
        int64_t pass = arrival + PASSER_COST_US;
        int64_t latest = ahead->sector_end_us - 50000;   /* must cross the line first */
        if (pass > latest) {
            pass = latest;
        }
        if (pass <= now) {
            pass = now + (ahead->sector_end_us - now) / 2;
        }
        return pass;
    }
    return ahead->sector_end_us + HELD_UP_GAP_US;    /* held up behind */
}
/* @lab:end */

static void schedule_next_sector(Race *race, Driver *driver, int64_t now, int64_t extra_us, bool traffic)
{
    int64_t sector = natural_sector_us(race, driver);
    int64_t arrival = traffic ? arrival_with_traffic(race, driver, now, sector) : now + sector + extra_us;
    if (traffic) {
        arrival += extra_us;
    }
    if (arrival <= now) {
        arrival = now + 1;
    }
    driver->sector_start_us = now;
    driver->sector_end_us = arrival;
    schedule(race, arrival, EVENT_SECTOR_END, driver->id, CONTROL_NONE, 0);
}

/* ------------------------------------------------------------------ */
/* Strategy                                                            */
/* ------------------------------------------------------------------ */

StrategyInput race_strategy_input(const Race *race, const Driver *driver)
{
    StrategyInput input = strategy_default_input();
    input.model = race->model;
    input.laps_done = driver->laps_completed;
    input.choose_start_compound = driver->laps_completed == 0 && race->clock_us == 0;
    input.current_compound = driver->tyre.compound;
    input.current_age = driver->tyre.age_laps;
    /* Before the start no tyre has been raced yet: the start compound is a choice. */
    input.compounds_used_mask = input.choose_start_compound ? 0 : driver->compounds_used_mask;
    input.driver_offset_us = driver->skill_offset_us;
    input.weather = race->weather;
    input.pit_loss_us = race->model.pit_lane_us + EXPECTED_STATIONARY_US;
    input.pit_loss_discounted_us = input.pit_loss_us;
    input.discount_until_lap = -1;
    if (race->neutral != NEUTRAL_NONE) {
        int32_t factor = race->neutral == NEUTRAL_SC ? SC_PIT_PERMILLE : VSC_PIT_PERMILLE;
        input.pit_loss_discounted_us = race->model.pit_lane_us * factor / 1000 + EXPECTED_STATIONARY_US;
        input.discount_until_lap = driver->laps_completed + 1;   /* only the stop at the end of this lap */
    }
    int32_t stops_made = driver->pit_history.size;
    input.max_stops = 3 - stops_made < 0 ? 0 : (3 - stops_made > 2 ? 2 : 3 - stops_made);
    input.lap_step = race->config.strategy_lap_step;
    input.top_k = 3;
    input.node_budget = race->config.strategy_budget;
    return input;
}

/* Plans (or re-plans) one car's stops with the strategy search. */
static void plan_driver(Race *race, Driver *driver, bool pick_variety)
{
    if (driver->laps_completed >= race->model.race_laps - 1) {
        return;
    }
    StrategyInput input = race_strategy_input(race, driver);
    StrategySearch search;
    if (!strategy_search_begin(&search, &input)) {
        return;
    }
    strategy_search_run(&search);
    RankedStrategy ranked[3];
    int32_t found = strategy_search_results(&search, ranked, 3);
    race->strategy_searches++;
    race->strategy_nodes += search.nodes_generated;
    strategy_search_end(&search);
    if (found == 0) {
        return;                                   /* keep the current plan */
    }
    int32_t choice = 0;
    if (pick_variety) {
        uint32_t roll = pcg32_below(&race->rng_strategy, 100u);  /* 70% best, 20% second, 10% third */
        choice = roll < 70 ? 0 : (roll < 90 ? 1 : 2);
        if (choice >= found) {
            choice = 0;
        }
    }
    int32_t old_next_pit = driver->next_stint < driver->plan.stint_count ? driver->plan.stints[driver->next_stint - 1].end_lap : -1;
    driver->plan = ranked[choice].plan;
    driver->next_stint = 1;                       /* stint 0 is the set fitted now */
    int32_t new_next_pit = driver->plan.stint_count > 1 ? driver->plan.stints[0].end_lap : -1;
    if (race->clock_us > 0 && new_next_pit != old_next_pit) {
        add_log(race, LOG_STRATEGY, driver->id, -1, new_next_pit, NULL);
    }
}

static void replan_all(Race *race)
{
    for (DListNode *node = race->standings.head; node != NULL; node = node->next) {
        if (node->driver->status == DRIVER_RUNNING) {
            plan_driver(race, node->driver, false);
        }
    }
}

bool race_set_plan(Race *race, int32_t car_id, const StrategyPlan *plan)
{
    if (car_id < 0 || car_id >= race->car_count || plan->stint_count < 1) {
        return false;
    }
    Driver *driver = &race->drivers[car_id];
    if (plan->start_lap != driver->laps_completed || plan->stints[0].compound != driver->tyre.compound) {
        return false;
    }
    /* Only a plan the strategy model accepts: laps in order, ending at the
       finish, stints within tyre limits, two compounds in the dry. */
    StrategyInput input = race_strategy_input(race, driver);
    if (strategy_evaluate_plan(&input, plan, NULL) < 0) {
        return false;
    }
    driver->plan = *plan;
    driver->next_stint = 1;
    add_log(race, LOG_STRATEGY, car_id, -1, plan->stint_count > 1 ? plan->stints[0].end_lap : -1, NULL);
    return true;
}

/* Detaches the DSA Lab's trace from every structure of the race. */
void race_detach_traces(Race *race)
{
    race->armed_trace = NULL;
    race->standings.trace = NULL;
    race->events.heap.trace = NULL;
    race->lap_bst.trace = NULL;
    race->lap_avl.trace = NULL;
    for (int32_t i = 0; i < race->car_count; i++) {
        race->drivers[i].pit_history.trace = NULL;
        race->drivers[i].telemetry.trace = NULL;
    }
}

/* ------------------------------------------------------------------ */
/* Creation                                                            */
/* ------------------------------------------------------------------ */

Race *race_create(const RaceConfig *config)
{
    const CircuitSpec *spec = circuit_spec(config->circuit_id);
    if (spec == NULL || config->car_count < 2 || config->car_count > MAX_CARS) {
        return NULL;
    }
    int32_t laps = config->laps == 0 ? spec->default_laps : config->laps;
    if (laps < 5 || laps > STRATEGY_MAX_LAPS) {
        return NULL;
    }
    Race *race = pitiq_calloc(1, sizeof(Race));
    if (race == NULL) {
        return NULL;
    }
    race->config = *config;
    race->config.laps = laps;
    race->car_count = config->car_count;
    race->fastest_lap_car = -1;
    race->log_hash = 2166136261u;

    dlist_init(&race->standings);
    bst_init(&race->lap_bst);
    avl_init(&race->lap_avl);
    fixed_pool_init(&race->event_pool);
    bool ok = circuit_build(&race->circuit, spec)
           && chained_hash_create(&race->driver_index, 8)
           && open_hash_create(&race->team_index, 8)
           && priority_queue_create(&race->events, 32)
           && simple_queue_create(&race->outbox, OUTBOX_CAPACITY);
    race->first_crossing_us = pitiq_calloc((size_t)laps * SECTOR_COUNT + 2, sizeof(int64_t));
    if (!ok || race->first_crossing_us == NULL) {
        race_destroy(race);
        return NULL;
    }

    race->model.base_lap_us = spec->base_lap_us;
    race->model.abrasiveness_permille = spec->abrasiveness_permille;
    race->model.race_laps = laps;
    race->model.pit_lane_us = spec->pit_lane_us;

    uint64_t mixed = splitmix64(config->seed);
    pcg32_seed(&race->rng_pace, mixed, 1);
    pcg32_seed(&race->rng_overtake, mixed, 2);
    pcg32_seed(&race->rng_incident, mixed, 3);
    pcg32_seed(&race->rng_weather, mixed, 4);
    pcg32_seed(&race->rng_pit, mixed, 5);
    pcg32_seed(&race->rng_strategy, mixed, 6);
    pcg32_seed(&race->rng_retirement, mixed, 7);

    for (int32_t t = 0; t < TEAM_COUNT; t++) {
        Team *team = &race->teams[t];
        team->id = t;
        strncpy(team->code, TEAMS[t].code, DRIVER_CODE_LENGTH - 1);
        strncpy(team->name, TEAMS[t].name, TEAM_NAME_LENGTH - 1);
        strncpy(team->colour, TEAMS[t].colour, sizeof team->colour - 1);
        team->car_offset_us = TEAMS[t].car_offset_us;
        ok = ok && open_hash_insert(&race->team_index, team->code, team);
    }

    /* Drivers, and qualifying: heap sort by pace + a little noise. */
    SortItem grid[MAX_CARS];
    for (int32_t i = 0; i < race->car_count && ok; i++) {
        Driver *driver = &race->drivers[i];
        const DriverData *data = &DRIVERS[i];
        ok = driver_init(driver, i, data->code, data->name, data->number, data->team);
        driver->skill_offset_us = TEAMS[data->team].car_offset_us + data->skill_us
                                + pcg32_range(&race->rng_pace, -150000, 150000);
        driver->consistency_us = pcg32_range(&race->rng_pace, 80000, 250000);
        driver->fuel_g = FUEL_START_G;
        driver->sector_node = clist_first(&race->circuit.sectors);
        driver->sector_index = 0;
        ok = ok && chained_hash_insert(&race->driver_index, driver->code, driver);
        grid[i].key = driver->skill_offset_us + gaussian_noise_us(&race->rng_pace, 120000);
        grid[i].id = i;
    }
    if (!ok) {
        race_destroy(race);
        return NULL;
    }
    heap_sort(grid, race->car_count, NULL, NULL);
    for (int32_t p = 0; p < race->car_count; p++) {
        Driver *driver = &race->drivers[grid[p].id];
        driver->grid_position = p + 1;
        race->standing_node[driver->id] = dlist_push_back(&race->standings, driver);
        if (race->standing_node[driver->id] == NULL) {
            race_destroy(race);
            return NULL;
        }
    }

    /* Every car plans its race, then lines up on the grid. */
    for (int32_t p = 0; p < race->car_count; p++) {
        Driver *driver = &race->drivers[grid[p].id];
        plan_driver(race, driver, true);
        driver->tyre = tyre_new(driver->plan.stint_count > 0 ? driver->plan.stints[0].compound : COMPOUND_MEDIUM);
        driver->compounds_used_mask = 1 << driver->tyre.compound;
        int64_t start = (int64_t)p * GRID_STAGGER_US;
        driver->lap_start_us = 0;
        schedule_next_sector(race, driver, start, 0, false);
    }
    add_log(race, LOG_START, -1, -1, laps, NULL);
    return race;
}

void race_destroy(Race *race)
{
    if (race == NULL) {
        return;
    }
    for (int32_t i = 0; i < race->car_count; i++) {
        driver_destroy(&race->drivers[i]);
    }
    dlist_destroy(&race->standings);
    chained_hash_destroy(&race->driver_index);
    open_hash_destroy(&race->team_index);
    priority_queue_destroy(&race->events);
    simple_queue_destroy(&race->outbox);
    bst_destroy(&race->lap_bst);
    avl_destroy(&race->lap_avl);
    circuit_destroy(&race->circuit);
    pitiq_free(race->first_crossing_us);
    pitiq_free(race->log);
    pitiq_free(race);
}

/* ------------------------------------------------------------------ */
/* Event handlers                                                      */
/* ------------------------------------------------------------------ */

static void maybe_finish_race(Race *race)
{
    for (int32_t i = 0; i < race->car_count; i++) {
        if (race->drivers[i].status == DRIVER_RUNNING) {
            return;
        }
    }
    race->finished = true;
}

/* Things decided once per lap, when the leader crosses the line. */
static void leader_completed_lap(Race *race, const HeapItem *cause)
{
    int32_t lap = race->leader_laps;
    if (lap >= race->model.race_laps) {
        race->chequered = true;
        add_log(race, LOG_CHEQUERED, race->standings.head->driver->id, -1, lap, cause);
        return;
    }
    if (race->neutral != NEUTRAL_NONE && lap >= race->neutral_until_lap) {
        schedule(race, race->clock_us, EVENT_RACE_CONTROL, -1,
                 race->neutral == NEUTRAL_SC ? CONTROL_SC_IN : CONTROL_VSC_END, 0);
    } else if (race->config.incidents && race->neutral == NEUTRAL_NONE && lap < race->model.race_laps - 3) {
        uint32_t chance = (uint32_t)(INCIDENT_PER_10000 * weather_incident_multiplier(race->weather));
        if (pcg32_chance(&race->rng_incident, chance)) {
            bool full_safety_car = pcg32_chance(&race->rng_incident, SC_SHARE_PER_10000);
            int64_t when = race->clock_us + pcg32_range(&race->rng_incident, 5000000, race->model.base_lap_us * 8 / 10);
            schedule(race, when, EVENT_RACE_CONTROL, -1, full_safety_car ? CONTROL_SC_DEPLOY : CONTROL_VSC_DEPLOY, 0);
        }
    }
    if (race->config.weather_changes) {
        Weather next = weather_next(race->weather, &race->rng_weather);
        if (next != race->weather) {
            schedule(race, race->clock_us, EVENT_RACE_CONTROL, -1, CONTROL_WEATHER, (int32_t)next);
        }
    }
}

static void record_lap(Race *race, Driver *driver, const HeapItem *cause)
{
    int64_t lap_time = race->clock_us - driver->lap_start_us;
    driver->laps_completed++;
    driver->last_lap_us = lap_time;
    driver->lap_start_us = race->clock_us;
    tyre_complete_lap(&driver->tyre);
    driver->fuel_g = fuel_at_lap_g(&race->model, driver->laps_completed + 1);
    if (driver->best_lap_us == 0 || lap_time < driver->best_lap_us) {
        driver->best_lap_us = lap_time;
    }
    LapRecord record;
    record.lap_time_us = lap_time;
    record.driver_id = driver->id;
    record.lap = driver->laps_completed;
    /* The same laps go into both trees. If memory runs out mid-race the race
       goes on (the trees are an index, not the race state) and the missing
       entries are counted and reported as lapIndexDropped. */
    if (!bst_insert(&race->lap_bst, record)) {
        race->lap_index_dropped++;
    }
    if (!avl_insert(&race->lap_avl, record)) {
        race->lap_index_dropped++;
    }
    if (driver->laps_completed > 1 && !driver->in_pit_lane
        && (race->fastest_lap_us == 0 || lap_time < race->fastest_lap_us)) {
        race->fastest_lap_us = lap_time;
        race->fastest_lap_car = driver->id;
        add_log(race, LOG_FASTEST_LAP, driver->id, -1, driver->laps_completed, cause);
    }
}

/* @lab:begin race_sector_end */
static void handle_sector_end(Race *race, Driver *driver, const HeapItem *cause)
{
    if (driver->status != DRIVER_RUNNING) {
        return;                                   /* stale event for a retired car */
    }
    int64_t sector_time = race->clock_us - driver->sector_start_us;
    circular_queue_enqueue(&driver->telemetry, queue_item_value(driver->sector_index, sector_time));

    /* Cross the line at the end of the sector. */
    driver->boundaries_crossed++;
    driver->crossing_us[driver->boundaries_crossed % 4] = race->clock_us;
    if (race->first_crossing_us[driver->boundaries_crossed] == 0) {
        race->first_crossing_us[driver->boundaries_crossed] = race->clock_us;  /* first car here */
    }
    bool was_in_pit_lane = driver->in_pit_lane;
    driver->in_pit_lane = false;

    /* Overtakes: while the car in front has crossed fewer lines, swap them. O(1) per swap. */
    DListNode *node = race->standing_node[driver->id];
    while (node->prev != NULL && node->prev->driver->boundaries_crossed < driver->boundaries_crossed) {
        Driver *passed = node->prev->driver;
        dlist_swap_adjacent(&race->standings, node->prev, node);
        if (passed->status == DRIVER_RUNNING) {
            driver->overtakes_made++;
            add_log(race, LOG_OVERTAKE, driver->id, passed->id, passed->in_pit_lane ? 1 : 0, cause);
        }
    }

    /* Move to the next sector of the circular list (wraps to S1 at the line). */
    driver->sector_node = clist_advance(&race->circuit.sectors, driver->sector_node);
    driver->sector_index = driver->sector_node->sector.index;

    if (driver->sector_index == 0) {              /* completed a lap */
        record_lap(race, driver, cause);
        if (race->standings.head->driver == driver && driver->laps_completed > race->leader_laps) {
            race->leader_laps = driver->laps_completed;
            leader_completed_lap(race, cause);
        }
        if (race->chequered) {
            driver->status = DRIVER_FINISHED;
            driver->finish_us = race->clock_us;
            add_log(race, LOG_FINISH, driver->id, -1, driver->laps_completed, cause);
            maybe_finish_race(race);
            return;
        }
        if (race->config.retirements) {
            uint32_t chance = MECHANICAL_PER_10000;
            if (race->weather == WEATHER_WET && driver->overtake_attempts > 0) {
                chance += WET_CONTACT_PER_10000 / 10;
            }
            if (pcg32_chance(&race->rng_retirement, chance)) {
                schedule(race, race->clock_us + pcg32_range(&race->rng_retirement, 1000000, race->model.base_lap_us / 2),
                         EVENT_RETIREMENT, driver->id, CONTROL_NONE, 0);
            }
        }
        bool pit_due = driver->next_stint < driver->plan.stint_count
                    && driver->plan.stints[driver->next_stint - 1].end_lap <= driver->laps_completed;
        if (pit_due) {
            schedule(race, race->clock_us, EVENT_PIT_STOP, driver->id, CONTROL_NONE, 0);
            return;                               /* the pit stop schedules the next sector */
        }
    }
    (void)was_in_pit_lane;
    schedule_next_sector(race, driver, race->clock_us, 0, true);
}
/* @lab:end */

/* @lab:begin race_pit_stop */
static void handle_pit_stop(Race *race, Driver *driver, const HeapItem *cause)
{
    if (driver->status != DRIVER_RUNNING) {
        return;
    }
    /* The stop was queued when the car crossed the line. A race-control event
       at the same instant (safety car, weather) or a plan applied by the user
       may have replaced the plan since then, so ask the CURRENT plan again.
       If it no longer has a stop due now, the car stays out. */
    bool still_due = driver->next_stint < driver->plan.stint_count
                  && driver->plan.stints[driver->next_stint - 1].end_lap <= driver->laps_completed;
    if (!still_due) {
        schedule_next_sector(race, driver, race->clock_us, 0, true);
        return;
    }
    Compound old_compound = driver->tyre.compound;
    int32_t old_age = driver->tyre.age_laps;
    Compound new_compound = driver->plan.stints[driver->next_stint].compound;
    driver->next_stint++;

    int32_t factor = race->neutral == NEUTRAL_SC ? SC_PIT_PERMILLE : (race->neutral == NEUTRAL_VSC ? VSC_PIT_PERMILLE : 1000);
    int64_t stationary = stationary_time_us(&race->rng_pit);
    int64_t loss = race->model.pit_lane_us * factor / 1000 + stationary;
    PitStop stop = pit_stop_make(driver->laps_completed, old_compound, old_age, new_compound, stationary, loss,
                                 race->neutral);
    driver_record_pit_stop(driver, stop);         /* append to the singly linked list */
    driver->tyre = tyre_new(new_compound);
    driver->compounds_used_mask |= 1 << new_compound;
    driver->in_pit_lane = true;
    add_log(race, LOG_PIT, driver->id, -1, (int32_t)new_compound, cause);
    schedule_next_sector(race, driver, race->clock_us, loss, false);
}
/* @lab:end */

static void handle_retirement(Race *race, Driver *driver, const HeapItem *cause)
{
    if (driver->status != DRIVER_RUNNING) {
        return;
    }
    driver->status = DRIVER_RETIRED;
    driver->retired_on_lap = driver->laps_completed;
    dlist_unlink(&race->standings, race->standing_node[driver->id]);   /* O(1) with prev/next */
    race->standing_node[driver->id] = NULL;
    race->retired_order[race->retired_count] = driver->id;
    race->retired_count++;
    add_log(race, LOG_RETIREMENT, driver->id, -1, driver->laps_completed, cause);
    if (race->config.incidents && race->neutral == NEUTRAL_NONE && !race->chequered
        && pcg32_chance(&race->rng_retirement, RETIREMENT_SC_PER_10000)) {
        schedule(race, race->clock_us + 2000000, EVENT_RACE_CONTROL, -1, CONTROL_SC_DEPLOY, 0);
    }
    maybe_finish_race(race);
}

static void handle_race_control(Race *race, const RaceEvent *event, const HeapItem *cause)
{
    switch (event->action) {
    case CONTROL_SC_DEPLOY:
    case CONTROL_VSC_DEPLOY:
        if (race->neutral != NEUTRAL_NONE || race->chequered) {
            return;                               /* already neutralised */
        }
        if (event->action == CONTROL_SC_DEPLOY) {
            race->neutral = NEUTRAL_SC;
            race->neutral_until_lap = race->leader_laps + (int32_t)pcg32_range(&race->rng_incident, 3, 5);
            race->safety_cars++;
            add_log(race, LOG_SAFETY_CAR, -1, -1, race->neutral_until_lap, cause);
        } else {
            race->neutral = NEUTRAL_VSC;
            race->neutral_until_lap = race->leader_laps + (int32_t)pcg32_range(&race->rng_incident, 1, 3);
            race->virtual_safety_cars++;
            add_log(race, LOG_VSC, -1, -1, race->neutral_until_lap, cause);
        }
        replan_all(race);                         /* a cheap pit stop may now be worth it */
        break;
    case CONTROL_SC_IN:
        if (race->neutral == NEUTRAL_SC) {
            race->neutral = NEUTRAL_NONE;
            add_log(race, LOG_SAFETY_CAR_IN, -1, -1, 0, cause);
        }
        break;
    case CONTROL_VSC_END:
        if (race->neutral == NEUTRAL_VSC) {
            race->neutral = NEUTRAL_NONE;
            add_log(race, LOG_VSC_END, -1, -1, 0, cause);
        }
        break;
    case CONTROL_WEATHER:
        if ((Weather)event->value != race->weather) {
            race->weather = (Weather)event->value;
            add_log(race, LOG_WEATHER, -1, -1, event->value, cause);
            replan_all(race);
        }
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Main loop                                                           */
/* ------------------------------------------------------------------ */

int64_t race_next_event_time(const Race *race)
{
    HeapItem next;
    return priority_queue_peek(&race->events, &next) ? next.primary : -1;
}

/* @lab:begin race_process_one_event */
static bool process_one_event(Race *race)
{
    HeapItem item;
    if (race->finished || !priority_queue_pop(&race->events, &item)) {
        return false;                             /* earliest event, ties broken deterministically */
    }
    RaceEvent event = *fixed_pool_get(&race->event_pool, item.payload);
    fixed_pool_release(&race->event_pool, item.payload);   /* slot back on the free list */
    race->clock_us = item.primary;                /* jump the clock to the event */
    race->events_processed++;
    Driver *driver = event.car_id >= 0 ? &race->drivers[event.car_id] : NULL;
    switch (event.type) {
    case EVENT_SECTOR_END:   handle_sector_end(race, driver, &item); break;
    case EVENT_PIT_STOP:     handle_pit_stop(race, driver, &item); break;
    case EVENT_RETIREMENT:   handle_retirement(race, driver, &item); break;
    case EVENT_RACE_CONTROL: handle_race_control(race, &event, &item); break;
    default: break;
    }
    if (race->armed_trace != NULL && race->armed_trace->count > 0) {
        race_detach_traces(race);                 /* traced one operation: detach */
    }
    return true;
}
/* @lab:end */

int32_t race_step_events(Race *race, int32_t count)
{
    int32_t done = 0;
    while (done < count && process_one_event(race)) {
        done++;
    }
    return done;
}

int32_t race_advance_to(Race *race, int64_t time_us)
{
    int32_t done = 0;
    HeapItem next;
    while (!race->finished && priority_queue_peek(&race->events, &next) && next.primary <= time_us) {
        process_one_event(race);
        done++;
    }
    if (time_us > race->clock_us && !race->finished) {
        race->clock_us = time_us;                 /* time passes even without events */
    }
    return done;
}

int32_t race_advance_laps(Race *race, int32_t laps)
{
    int32_t target = race->leader_laps + laps;
    int32_t done = 0;
    while (!race->finished && race->leader_laps < target && process_one_event(race)) {
        done++;
    }
    return done;
}

int32_t race_run_to_finish(Race *race)
{
    int32_t done = 0;
    while (process_one_event(race)) {
        done++;
    }
    return done;
}

static bool force(Race *race, RaceControlAction action, int32_t value)
{
    if (race->finished || race->chequered) {
        return false;
    }
    return schedule(race, race->clock_us, EVENT_RACE_CONTROL, -1, action, value);
}

bool race_force_safety_car(Race *race) { return race->neutral == NEUTRAL_NONE && force(race, CONTROL_SC_DEPLOY, 0); }
bool race_force_vsc(Race *race) { return race->neutral == NEUTRAL_NONE && force(race, CONTROL_VSC_DEPLOY, 0); }
bool race_force_rain(Race *race) { return race->weather != WEATHER_WET && force(race, CONTROL_WEATHER, WEATHER_WET); }

bool race_force_retirement(Race *race, int32_t car_id)
{
    if (car_id < 0 || car_id >= race->car_count || race->drivers[car_id].status != DRIVER_RUNNING || race->finished) {
        return false;
    }
    return schedule(race, race->clock_us, EVENT_RETIREMENT, car_id, CONTROL_NONE, 0);
}

/* ------------------------------------------------------------------ */
/* Queries                                                             */
/* ------------------------------------------------------------------ */

Driver *race_find_driver(Race *race, const char *code)
{
    return chained_hash_find(&race->driver_index, code);
}

Team *race_find_team(Race *race, const char *code)
{
    return open_hash_find(&race->team_index, code);
}

int32_t race_position_of(const Race *race, int32_t car_id)
{
    if (race->standing_node[car_id] != NULL) {
        return dlist_position_of(&race->standings, race->standing_node[car_id]);
    }
    for (int32_t i = 0; i < race->retired_count; i++) {
        if (race->retired_order[i] == car_id) {
            return race->standings.size + race->retired_count - i;   /* last retirement ranks highest */
        }
    }
    return -1;
}

int32_t race_laps_down(const Race *race, const Driver *driver)
{
    if (race->standings.head == NULL) {
        return 0;
    }
    int32_t behind = race->standings.head->driver->boundaries_crossed - driver->boundaries_crossed;
    return behind >= SECTOR_COUNT ? behind / SECTOR_COUNT : 0;
}

int64_t race_gap_to_leader_us(const Race *race, const Driver *driver)
{
    int32_t boundary = driver->boundaries_crossed;
    if (boundary == 0 || race_laps_down(race, driver) > 0) {
        return boundary == 0 ? 0 : -1;
    }
    return driver->crossing_us[boundary % 4] - race->first_crossing_us[boundary];
}

int64_t race_interval_us(const Race *race, const Driver *driver)
{
    const DListNode *node = race->standing_node[driver->id];
    if (node == NULL || node->prev == NULL || driver->boundaries_crossed == 0) {
        return -1;
    }
    const Driver *ahead = node->prev->driver;
    int32_t boundary = driver->boundaries_crossed;
    if (ahead->boundaries_crossed - boundary >= 4) {
        return -1;
    }
    return driver->crossing_us[boundary % 4] - ahead->crossing_us[boundary % 4];
}

/* ------------------------------------------------------------------ */
/* JSON                                                                */
/* ------------------------------------------------------------------ */

void race_config_to_json(const Race *race, JsonWriter *out)
{
    json_begin_object(out);
    json_key_int(out, "seed", (int64_t)race->config.seed);
    json_key_int(out, "circuitId", race->config.circuit_id);
    json_key_int(out, "laps", race->config.laps);
    json_key_int(out, "carCount", race->car_count);
    json_key_bool(out, "incidents", race->config.incidents);
    json_key_bool(out, "weatherChanges", race->config.weather_changes);
    json_key_bool(out, "retirements", race->config.retirements);
    json_key(out, "teams");
    json_begin_array(out);
    for (int32_t t = 0; t < TEAM_COUNT; t++) {
        json_begin_object(out);
        json_key_int(out, "id", t);
        json_key_string(out, "code", race->teams[t].code);
        json_key_string(out, "name", race->teams[t].name);
        json_key_string(out, "colour", race->teams[t].colour);
        json_end_object(out);
    }
    json_end_array(out);
    json_key(out, "drivers");
    json_begin_array(out);
    for (int32_t i = 0; i < race->car_count; i++) {
        const Driver *d = &race->drivers[i];
        json_begin_object(out);
        json_key_int(out, "id", d->id);
        json_key_string(out, "code", d->code);
        json_key_string(out, "name", d->name);
        json_key_int(out, "number", d->number);
        json_key_int(out, "teamId", d->team_id);
        json_key_int(out, "grid", d->grid_position);
        json_key_int(out, "paceOffsetUs", d->skill_offset_us);
        json_key_int(out, "consistencyUs", d->consistency_us);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

static void write_plan(JsonWriter *out, const StrategyPlan *plan, int32_t next_stint)
{
    json_begin_object(out);
    json_key_int(out, "nextStint", next_stint);
    json_key(out, "stints");
    json_begin_array(out);
    for (int32_t i = 0; i < plan->stint_count; i++) {
        json_begin_object(out);
        json_key_string(out, "compound", compound_name(plan->stints[i].compound));
        json_key_int(out, "toLap", plan->stints[i].end_lap);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void race_driver_to_json(const Race *race, const Driver *driver, JsonWriter *out, bool details)
{
    json_begin_object(out);
    json_key_int(out, "id", driver->id);
    json_key_string(out, "code", driver->code);
    json_key_int(out, "position", race_position_of(race, driver->id));
    json_key_string(out, "status", driver_status_name(driver->status));
    json_key_int(out, "laps", driver->laps_completed);
    json_key_int(out, "lapsDown", race_laps_down(race, driver));
    json_key_int(out, "sector", driver->sector_index);
    json_key_string(out, "compound", compound_name(driver->tyre.compound));
    json_key_int(out, "tyreAge", driver->tyre.age_laps);
    json_key_int(out, "fuelG", driver->fuel_g);
    json_key_bool(out, "inPitLane", driver->in_pit_lane);
    json_key_int(out, "pitStops", driver->pit_history.size);
    json_key_int(out, "gapUs", race_gap_to_leader_us(race, driver));
    json_key_int(out, "intervalUs", race_interval_us(race, driver));
    json_key_int(out, "lastLapUs", driver->last_lap_us);
    json_key_int(out, "bestLapUs", driver->best_lap_us);
    json_key_int(out, "overtakes", driver->overtakes_made);
    if (details) {
        json_key(out, "plan");
        write_plan(out, &driver->plan, driver->next_stint);
        json_key(out, "pitHistory");
        slist_to_json(&driver->pit_history, out);
        json_key(out, "telemetry");
        circular_queue_to_json(&driver->telemetry, out);
        json_key_int(out, "expectedLapUs", expected_lap_us(race, driver));
    }
    json_end_object(out);
}

void race_state_to_json(const Race *race, JsonWriter *out)
{
    json_begin_object(out);
    json_key_int(out, "clockUs", race->clock_us);
    json_key_int(out, "leaderLaps", race->leader_laps);
    json_key_int(out, "laps", race->config.laps);
    json_key_string(out, "weather", weather_name(race->weather));
    json_key_string(out, "flag", race->neutral == NEUTRAL_SC ? "sc" : (race->neutral == NEUTRAL_VSC ? "vsc" : (race->chequered ? "chequered" : "green")));
    json_key_bool(out, "finished", race->finished);
    json_key_int(out, "eventsProcessed", race->events_processed);
    json_key_int(out, "pendingEvents", priority_queue_size(&race->events));
    json_key_int(out, "logCount", race->log_count);
    json_key_int(out, "logHash", race->log_hash);
    json_key_int(out, "fastestLapUs", race->fastest_lap_us);
    json_key_int(out, "fastestLapCar", race->fastest_lap_car);
    json_key_int(out, "strategySearches", race->strategy_searches);
    json_key_int(out, "strategyNodes", race->strategy_nodes);
    json_key_int(out, "poolUsed", race->event_pool.used);
    json_key_int(out, "poolPeak", race->event_pool.peak_used);
    json_key_int(out, "lapIndexDropped", race->lap_index_dropped);
    json_key(out, "order");
    json_begin_array(out);
    for (const DListNode *node = race->standings.head; node != NULL; node = node->next) {
        race_driver_to_json(race, node->driver, out, false);
    }
    for (int32_t i = race->retired_count - 1; i >= 0; i--) {
        race_driver_to_json(race, &race->drivers[race->retired_order[i]], out, false);
    }
    json_end_array(out);
    json_end_object(out);
}

void race_log_to_json(const Race *race, JsonWriter *out, int32_t from_index, int32_t max_entries)
{
    json_begin_array(out);
    for (int32_t i = from_index < 0 ? 0 : from_index; i < race->log_count && i - from_index < max_entries; i++) {
        const LogEntry *entry = &race->log[i];
        json_begin_object(out);
        json_key_int(out, "index", i);
        json_key_int(out, "timeUs", entry->time_us);
        json_key_int(out, "lap", entry->lap);
        json_key_string(out, "kind", log_kind_name(entry->kind));
        json_key_int(out, "car", entry->car_id);
        json_key_int(out, "other", entry->other_id);
        json_key_int(out, "value", entry->value);
        json_key_int(out, "eventClass", entry->event_class);
        json_key_int(out, "sequence", entry->sequence);
        json_end_object(out);
    }
    json_end_array(out);
}
