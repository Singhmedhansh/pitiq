/*
 * circuit.h — the three PitIQ circuits.
 *
 * Each circuit is a SIMPLIFIED, APPROXIMATE trace of a real venue's shape,
 * drawn by hand for this project (coordinates 0..1000). Lengths are scaled
 * so the outline matches the published lap length. They are not survey data.
 *
 * Building a circuit creates three of the syllabus structures:
 *   sectors — CIRCULAR LINKED LIST of the three timing sectors
 *   graph   — ADJACENCY LIST of corners, sector lines and the pit lane
 *   matrix  — the same graph as an ADJACENCY MATRIX
 * Ownership: Circuit owns all three plus its distance arrays.
 */
#ifndef PITIQ_SIM_CIRCUIT_H
#define PITIQ_SIM_CIRCUIT_H

#include "pitiq/core/json_writer.h"
#include "pitiq/dsa/clist.h"
#include "pitiq/dsa/graph_list.h"
#include "pitiq/dsa/graph_matrix.h"

#include <stdbool.h>
#include <stdint.h>

#define CIRCUIT_COUNT 3
#define SECTOR_COUNT 3

typedef struct CircuitPoint {
    int32_t x;
    int32_t y;
} CircuitPoint;

typedef struct CornerSpec {
    int32_t     outline_index;
    const char *name;
    VertexKind  kind;
} CornerSpec;

typedef struct CircuitSpec {
    int32_t             id;
    const char         *key;            /* "monza" */
    const char         *name;           /* shown in the UI */
    const char         *country;
    int32_t             length_m;
    int32_t             default_laps;
    int64_t             base_lap_us;
    int32_t             abrasiveness_permille;
    int64_t             pit_lane_us;
    int64_t             overtake_difficulty_us;
    const CircuitPoint *outline;        /* driving order, start/finish first */
    int32_t             outline_count;
    const CircuitPoint *pit_lane;       /* from pit entry to pit exit */
    int32_t             pit_lane_count;
    int32_t             pit_entry_index;  /* outline point where the pit lane leaves */
    int32_t             pit_exit_index;   /* outline point where it rejoins */
    const CornerSpec   *corners;
    int32_t             corner_count;
    int32_t             sector_end_index[SECTOR_COUNT - 1]; /* outline indices ending S1 and S2 */
} CircuitSpec;

typedef struct Circuit {
    const CircuitSpec *spec;
    CList        sectors;               /* circular list of Sector */
    GraphList    graph;
    GraphMatrix  matrix;
    int32_t     *outline_distance_m;    /* cumulative distance at each outline point (count + 1) */
    int32_t      sector_start_m[SECTOR_COUNT];
    int32_t      sector_length_m[SECTOR_COUNT];
    int32_t      start_vertex;          /* start/finish line */
    int32_t      pit_entry_vertex;
    int32_t      pit_box_vertex;
    int32_t      pit_exit_vertex;
} Circuit;

const CircuitSpec *circuit_spec(int32_t id);              /* NULL if out of range */
const CircuitSpec *circuit_spec_by_key(const char *key);
bool  circuit_build(Circuit *circuit, const CircuitSpec *spec);   /* false if out of memory */
void  circuit_destroy(Circuit *circuit);
int64_t integer_sqrt(int64_t value);                       /* floor(sqrt(value)), integer only */
void  circuit_to_json(const Circuit *circuit, JsonWriter *out);

#endif
