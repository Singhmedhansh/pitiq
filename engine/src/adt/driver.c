#include "pitiq/adt/driver.h"

#include <string.h>

bool driver_init(Driver *driver, int32_t id, const char *code, const char *name,
                 int32_t number, int32_t team_id)
{
    memset(driver, 0, sizeof *driver);
    driver->id = id;
    strncpy(driver->code, code, DRIVER_CODE_LENGTH - 1);
    strncpy(driver->name, name, DRIVER_NAME_LENGTH - 1);
    driver->number = number;
    driver->team_id = team_id;
    driver->status = DRIVER_RUNNING;
    driver->tyre = tyre_new(COMPOUND_MEDIUM);
    driver->plan = strategy_plan_empty(0, 0);
    driver->best_lap_us = 0;
    slist_init(&driver->pit_history);
    return circular_queue_create(&driver->telemetry, TELEMETRY_CAPACITY, CQ_OVERWRITE_OLDEST);
}

void driver_destroy(Driver *driver)
{
    slist_destroy(&driver->pit_history);
    circular_queue_destroy(&driver->telemetry);
}

bool driver_record_pit_stop(Driver *driver, PitStop stop)
{
    return slist_append(&driver->pit_history, stop);
}

const char *driver_status_name(DriverStatus status)
{
    switch (status) {
    case DRIVER_RUNNING:  return "running";
    case DRIVER_FINISHED: return "finished";
    case DRIVER_RETIRED:  return "retired";
    default:              return "unknown";
    }
}
