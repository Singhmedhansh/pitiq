/* lap_record.h — one completed lap, the key stored in the BST and AVL tree. */
#ifndef PITIQ_ADT_LAP_RECORD_H
#define PITIQ_ADT_LAP_RECORD_H
#include <stdint.h>
typedef struct LapRecord {
    int64_t lap_time_us;
    int32_t driver_id;
    int32_t lap;
} LapRecord;
/* Orders by lap time, then driver id, then lap: <0, 0 or >0. */
int lap_record_compare(const LapRecord *a, const LapRecord *b);
#endif
