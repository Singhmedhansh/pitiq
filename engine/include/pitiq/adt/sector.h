/* sector.h — one timing sector of a circuit (stored in the circular list). */
#ifndef PITIQ_ADT_SECTOR_H
#define PITIQ_ADT_SECTOR_H
#include <stdint.h>
typedef struct Sector {
    int32_t index;        /* 0, 1, 2 */
    char    name[8];      /* "S1" ... */
    int32_t share_ppm;    /* share of the lap time, parts per million */
    int32_t length_m;     /* length in metres */
    int32_t end_vertex;   /* circuit-graph vertex at the end of the sector */
} Sector;
#endif
