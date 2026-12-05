#include "pitiq/adt/race_event.h"

const char *race_event_type_name(RaceEventType type)
{
    switch (type) {
    case EVENT_RACE_CONTROL: return "race_control";
    case EVENT_RETIREMENT:   return "retirement";
    case EVENT_PIT_STOP:     return "pit_stop";
    case EVENT_SECTOR_END:   return "sector_end";
    default:                 return "unknown";
    }
}

const char *race_control_action_name(RaceControlAction action)
{
    switch (action) {
    case CONTROL_SC_DEPLOY:  return "safety_car_deployed";
    case CONTROL_SC_IN:      return "safety_car_in";
    case CONTROL_VSC_DEPLOY: return "vsc_deployed";
    case CONTROL_VSC_END:    return "vsc_ended";
    case CONTROL_WEATHER:    return "weather_change";
    default:                 return "none";
    }
}
