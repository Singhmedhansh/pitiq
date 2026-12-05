/*
 * driver.h — Driver and Team abstract data types.
 *
 * A Driver holds everything the race engine knows about one car. Two of its
 * fields are themselves data structures from the syllabus:
 *   pit_history  — singly linked list of PitStop (Unit I)
 *   telemetry    — circular queue of recent sector times (Unit III)
 * Ownership: the Race owns every Driver; the driver owns these two structures.
 */
#ifndef PITIQ_ADT_DRIVER_H
#define PITIQ_ADT_DRIVER_H

#include "pitiq/adt/strategy_plan.h"
#include "pitiq/adt/tyre.h"
#include "pitiq/dsa/circular_queue.h"
#include "pitiq/dsa/clist.h"
#include "pitiq/dsa/slist.h"

#include <stdbool.h>
#include <stdint.h>

#define DRIVER_CODE_LENGTH 8   /* e.g. "VAR"; up to 7 characters + NUL */
#define DRIVER_NAME_LENGTH 32
#define TEAM_NAME_LENGTH 32
#define TELEMETRY_CAPACITY 12  /* sector times kept per driver */

typedef enum DriverStatus {
    DRIVER_RUNNING = 0,
    DRIVER_FINISHED = 1,
    DRIVER_RETIRED = 2
} DriverStatus;

typedef struct Team {
    int32_t id;
    char    code[DRIVER_CODE_LENGTH];   /* e.g. "VRT" */
    char    name[TEAM_NAME_LENGTH];
    char    colour[8];                  /* "#RRGGBB" for the UI */
    int64_t car_offset_us;              /* car performance offset per lap */
} Team;

typedef struct Driver {
    int32_t      id;
    char         code[DRIVER_CODE_LENGTH];
    char         name[DRIVER_NAME_LENGTH];
    int32_t      number;
    int32_t      team_id;
    int64_t      skill_offset_us;      /* driver + car pace offset per lap */
    int64_t      consistency_us;       /* lap-time standard deviation */

    DriverStatus status;
    int32_t      grid_position;        /* 1-based */
    Tyre         tyre;
    int32_t      compounds_used_mask;  /* bit k set if compound k was used */
    int32_t      fuel_g;

    int32_t      boundaries_crossed;   /* sectors completed in the race */
    int32_t      laps_completed;
    int32_t      sector_index;         /* sector currently being driven */
    CListNode   *sector_node;          /* the same sector in the circuit's circular list */
    int64_t      sector_start_us;      /* when the current sector began */
    int64_t      sector_end_us;        /* scheduled end of the current sector */
    int64_t      crossing_us[4];       /* time of the last 4 boundary crossings */
    int64_t      lap_start_us;
    int64_t      last_lap_us;
    int64_t      best_lap_us;
    int64_t      finish_us;
    int32_t      retired_on_lap;
    bool         pit_this_lap;         /* box at the end of the current lap */
    bool         in_pit_lane;          /* the current sector includes a stop */
    int32_t      overtakes_made;
    int32_t      overtake_attempts;

    StrategyPlan plan;                 /* planned stints for the rest of the race */
    int32_t      next_stint;           /* index into plan.stints */

    SList         pit_history;         /* owned */
    CircularQueue telemetry;           /* owned */
} Driver;

bool driver_init(Driver *driver, int32_t id, const char *code, const char *name,
                 int32_t number, int32_t team_id);    /* false if out of memory */
void driver_destroy(Driver *driver);                 /* frees pit history and telemetry */
bool driver_record_pit_stop(Driver *driver, PitStop stop);
const char *driver_status_name(DriverStatus status);

#endif
