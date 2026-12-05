/*
 * race_event.h — one scheduled race event (the payload kept in the event pool).
 * The time and ordering key live in the priority queue; this struct says
 * what should happen when the event is taken out of the queue.
 */
#ifndef PITIQ_ADT_RACE_EVENT_H
#define PITIQ_ADT_RACE_EVENT_H

#include <stdint.h>

typedef enum RaceEventType {
    /* Lower numbers are processed first when two events share a time. */
    EVENT_RACE_CONTROL = 0,  /* safety car, VSC, weather */
    EVENT_RETIREMENT = 1,
    EVENT_PIT_STOP = 2,
    EVENT_SECTOR_END = 3,
    EVENT_TYPE_COUNT = 4
} RaceEventType;

typedef enum RaceControlAction {
    CONTROL_NONE = 0,
    CONTROL_SC_DEPLOY,
    CONTROL_SC_IN,
    CONTROL_VSC_DEPLOY,
    CONTROL_VSC_END,
    CONTROL_WEATHER
} RaceControlAction;

typedef struct RaceEvent {
    RaceEventType     type;
    int32_t           car_id;   /* -1 for race-control events */
    RaceControlAction action;
    int32_t           value;    /* action-specific (e.g. new weather state) */
} RaceEvent;

const char *race_event_type_name(RaceEventType type);
const char *race_control_action_name(RaceControlAction action);

#endif
