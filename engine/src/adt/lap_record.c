#include "pitiq/adt/lap_record.h"

int lap_record_compare(const LapRecord *a, const LapRecord *b)
{
    if (a->lap_time_us != b->lap_time_us) {
        return a->lap_time_us < b->lap_time_us ? -1 : 1;
    }
    if (a->driver_id != b->driver_id) {
        return a->driver_id < b->driver_id ? -1 : 1;
    }
    if (a->lap != b->lap) {
        return a->lap < b->lap ? -1 : 1;
    }
    return 0;
}
