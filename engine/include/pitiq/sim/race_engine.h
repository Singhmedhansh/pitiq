/*
 * race_engine.h — the discrete-event race simulator.
 *
 * Simulated time is an integer number of microseconds. The race is a list
 * of future events kept in a PRIORITY QUEUE (binary min-heap). The engine
 * repeatedly removes the earliest event and processes it:
 *
 *   SECTOR_END   a car reaches the end of a sector: the CIRCULAR LIST gives
 *                the next sector; the DOUBLY LINKED LIST of standings is
 *                updated if it passed someone; its sector time goes into its
 *                CIRCULAR QUEUE of telemetry; at the line a LapRecord goes
 *                into the BST and the AVL tree; its next event is scheduled.
 *   PIT_STOP     tyres change; a PitStop is appended to the driver's
 *                SINGLY LINKED LIST of stops.
 *   RACE_CONTROL safety car, virtual safety car, weather change.
 *   RETIREMENT   the car is unlinked from the standings in O(1).
 *
 * Event payloads live in a FIXED POOL (static allocation), drivers are found
 * by code in a CHAINED HASH TABLE and teams in an OPEN-ADDRESSING table.
 * Every update the UI or CLI must show goes through a SIMPLE QUEUE outbox.
 *
 * All randomness comes from seeded PCG32 streams and the arithmetic is
 * integer only, so a seed and a configuration always give the same race.
 */
#ifndef PITIQ_SIM_RACE_ENGINE_H
#define PITIQ_SIM_RACE_ENGINE_H

#include "pitiq/adt/driver.h"
#include "pitiq/core/fixed_pool.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/pcg32.h"
#include "pitiq/dsa/avl.h"
#include "pitiq/dsa/bst.h"
#include "pitiq/dsa/dlist.h"
#include "pitiq/dsa/hash_chaining.h"
#include "pitiq/dsa/hash_open.h"
#include "pitiq/dsa/priority_queue.h"
#include "pitiq/dsa/simple_queue.h"
#include "pitiq/model/lap_time_model.h"
#include "pitiq/sim/circuit.h"
#include "pitiq/strategy/strategy_search.h"

#include <stdbool.h>
#include <stdint.h>

#define MAX_CARS 22
#define TEAM_COUNT 11
#define OUTBOX_CAPACITY 4096

typedef struct RaceConfig {
    uint64_t seed;
    int32_t  circuit_id;
    int32_t  laps;               /* 0 = circuit default */
    int32_t  car_count;          /* 2..22 */
    bool     incidents;          /* random safety cars / VSCs */
    bool     weather_changes;
    bool     retirements;
    int32_t  strategy_lap_step;  /* grid used when cars plan their stops */
    int64_t  strategy_budget;    /* node budget per car plan */
} RaceConfig;

typedef enum LogKind {
    LOG_START = 0,
    LOG_OVERTAKE,
    LOG_PIT,
    LOG_SAFETY_CAR,
    LOG_SAFETY_CAR_IN,
    LOG_VSC,
    LOG_VSC_END,
    LOG_WEATHER,
    LOG_RETIREMENT,
    LOG_FASTEST_LAP,
    LOG_STRATEGY,
    LOG_CHEQUERED,
    LOG_FINISH,
    LOG_KIND_COUNT
} LogKind;

typedef struct LogEntry {
    int64_t  time_us;
    int32_t  lap;            /* leader's lap when it happened */
    LogKind  kind;
    int32_t  car_id;         /* -1 if none */
    int32_t  other_id;       /* second car (overtakes), -1 if none */
    int32_t  value;          /* kind-specific: compound, weather, pit lap ... */
    int32_t  event_class;    /* priority-queue class of the event that caused it */
    uint32_t sequence;       /* its insertion number in the priority queue */
} LogEntry;

typedef struct Race {
    RaceConfig     config;
    Circuit        circuit;
    LapModel       model;
    Team           teams[TEAM_COUNT];
    Driver         drivers[MAX_CARS];
    int32_t        car_count;
    DList          standings;
    DListNode     *standing_node[MAX_CARS];   /* each car's node, for O(1) access */
    ChainedHash    driver_index;
    OpenHash       team_index;
    PriorityQueue  events;
    FixedPool      event_pool;                /* static allocation of event payloads */
    SimpleQueue    outbox;
    Bst            lap_bst;
    Avl            lap_avl;
    Pcg32          rng_pace;
    Pcg32          rng_overtake;
    Pcg32          rng_incident;
    Pcg32          rng_weather;
    Pcg32          rng_pit;
    Pcg32          rng_strategy;
    Pcg32          rng_retirement;  /* own stream: switching retirements off must not move safety cars */
    int64_t        clock_us;
    int32_t        leader_laps;
    Weather        weather;
    Neutralisation neutral;
    int32_t        neutral_until_lap;
    int32_t        safety_cars;
    int32_t        virtual_safety_cars;
    bool           chequered;
    bool           finished;
    int32_t        retired_order[MAX_CARS];
    int32_t        retired_count;
    int64_t       *first_crossing_us;         /* leader's time at each boundary */
    LogEntry      *log;
    int32_t        log_count;
    int32_t        log_capacity;
    uint32_t       log_hash;
    int64_t        events_processed;
    int64_t        fastest_lap_us;
    int32_t        fastest_lap_car;
    int32_t        strategy_searches;
    int64_t        strategy_nodes;
    int32_t        outbox_dropped;
    int32_t        lap_index_dropped;         /* lap-index inserts lost to out-of-memory */
    Trace         *armed_trace;               /* DSA Lab: one structure traced for one operation */
} Race;

RaceConfig race_default_config(void);
Race      *race_create(const RaceConfig *config);   /* NULL if out of memory or bad config */
void       race_destroy(Race *race);

int64_t race_next_event_time(const Race *race);     /* -1 if none */
int32_t race_step_events(Race *race, int32_t count);/* process up to count events */
int32_t race_advance_to(Race *race, int64_t time_us);/* process every event at or before time */
int32_t race_advance_laps(Race *race, int32_t laps);/* until the leader completes `laps` more */
int32_t race_run_to_finish(Race *race);

/* Demonstration triggers (schedule a race-control event now). */
bool race_force_safety_car(Race *race);
bool race_force_vsc(Race *race);
bool race_force_rain(Race *race);
bool race_force_retirement(Race *race, int32_t car_id);

Driver *race_find_driver(Race *race, const char *code);   /* via the hash table */
Team   *race_find_team(Race *race, const char *code);
int32_t race_position_of(const Race *race, int32_t car_id);/* 1-based, retired cars after runners */
int64_t race_gap_to_leader_us(const Race *race, const Driver *driver);  /* -1 if laps down */
int64_t race_interval_us(const Race *race, const Driver *driver);       /* -1 if no car ahead in reach */
int32_t race_laps_down(const Race *race, const Driver *driver);
StrategyInput race_strategy_input(const Race *race, const Driver *driver);
void       race_detach_traces(Race *race);        /* DSA Lab: no structure keeps a trace pointer */
bool    race_set_plan(Race *race, int32_t car_id, const StrategyPlan *plan);
int32_t race_drain_outbox(Race *race, int32_t *out_log_indices, int32_t capacity);

const char *log_kind_name(LogKind kind);
void race_config_to_json(const Race *race, JsonWriter *out);
void race_state_to_json(const Race *race, JsonWriter *out);
void race_log_to_json(const Race *race, JsonWriter *out, int32_t from_index, int32_t max_entries);
void race_driver_to_json(const Race *race, const Driver *driver, JsonWriter *out, bool details);

#endif
