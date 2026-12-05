#include "pitiq/sim/circuit.h"

#include "pitiq/core/memory.h"

#include <stddef.h>
#include <string.h>

/* ---------------- Monza (simplified, approximate) ---------------- */
static const CircuitPoint MONZA_OUTLINE[] = {
    {780, 880}, {560, 880}, {330, 880}, {260, 880}, {240, 858}, {262, 838}, {236, 818}, {170, 760},
    {120, 620}, {110, 520}, {126, 482}, {104, 458}, {110, 400}, {140, 300}, {200, 250}, {250, 200},
    {330, 170}, {520, 140}, {640, 120}, {700, 110}, {722, 140}, {752, 122}, {782, 152}, {820, 260},
    {860, 420}, {890, 600}, {920, 760}, {915, 850}, {880, 885}, {830, 885},
};
static const CircuitPoint MONZA_PIT[] = {{915, 860}, {870, 925}, {600, 925}, {420, 925}, {340, 895}};
static const CornerSpec MONZA_CORNERS[] = {
    {0, "Start/finish", VERTEX_SECTOR_LINE}, {2, "Pit exit merge", VERTEX_TRACK},
    {3, "Variante del Rettifilo", VERTEX_TRACK}, {7, "Curva Grande", VERTEX_TRACK},
    {9, "Sector 1 line", VERTEX_SECTOR_LINE}, {10, "Variante della Roggia", VERTEX_TRACK},
    {13, "Lesmo 1", VERTEX_TRACK}, {15, "Lesmo 2", VERTEX_TRACK}, {17, "Serraglio", VERTEX_TRACK},
    {19, "Sector 2 line", VERTEX_SECTOR_LINE}, {20, "Variante Ascari", VERTEX_TRACK},
    {24, "Back straight", VERTEX_TRACK}, {26, "Parabolica", VERTEX_TRACK},
    {27, "Pit entry", VERTEX_PIT_ENTRY},
};

/* ---------------- Silverstone (simplified, approximate) ---------------- */
static const CircuitPoint SILVERSTONE_OUTLINE[] = {
    {500, 880}, {650, 880}, {760, 860}, {820, 820}, {860, 760}, {820, 710}, {860, 650}, {900, 520},
    {890, 420}, {830, 380}, {790, 420}, {740, 450}, {640, 430}, {520, 380}, {430, 300}, {380, 260},
    {320, 280}, {280, 240}, {230, 270}, {180, 250}, {120, 330}, {100, 480}, {130, 600}, {200, 650},
    {260, 620}, {300, 680}, {340, 780}, {400, 860},
};
static const CircuitPoint SILVERSTONE_PIT[] = {{345, 800}, {430, 925}, {560, 930}, {630, 915}, {655, 885}};
static const CornerSpec SILVERSTONE_CORNERS[] = {
    {0, "Start/finish", VERTEX_SECTOR_LINE}, {1, "Pit exit merge", VERTEX_TRACK},
    {2, "Abbey", VERTEX_TRACK}, {3, "Farm", VERTEX_TRACK}, {4, "Village", VERTEX_TRACK},
    {5, "The Loop", VERTEX_TRACK}, {6, "Aintree", VERTEX_TRACK}, {7, "Sector 1 line", VERTEX_SECTOR_LINE},
    {8, "Brooklands", VERTEX_TRACK}, {10, "Luffield", VERTEX_TRACK}, {12, "Woodcote", VERTEX_TRACK},
    {13, "Copse", VERTEX_TRACK}, {15, "Maggotts", VERTEX_TRACK}, {16, "Becketts", VERTEX_TRACK},
    {19, "Sector 2 line", VERTEX_SECTOR_LINE}, {22, "Stowe", VERTEX_TRACK}, {24, "Vale", VERTEX_TRACK},
    {25, "Club", VERTEX_TRACK}, {26, "Pit entry", VERTEX_PIT_ENTRY},
};

/* ---------------- Monaco (simplified, approximate) ---------------- */
static const CircuitPoint MONACO_OUTLINE[] = {
    {300, 700}, {420, 700}, {470, 690}, {500, 640}, {560, 520}, {600, 400}, {640, 330}, {700, 330},
    {740, 380}, {780, 430}, {760, 470}, {720, 450}, {700, 500}, {740, 540}, {820, 560}, {900, 600},
    {880, 680}, {800, 720}, {760, 730}, {680, 760}, {600, 790}, {560, 770}, {520, 800}, {440, 810},
    {380, 830}, {340, 800}, {280, 760}, {260, 720},
};
static const CircuitPoint MONACO_PIT[] = {{372, 812}, {320, 748}, {400, 738}, {480, 728}, {500, 655}};
static const CornerSpec MONACO_CORNERS[] = {
    {0, "Start/finish", VERTEX_SECTOR_LINE}, {2, "Sainte Devote", VERTEX_TRACK},
    {3, "Pit exit merge", VERTEX_TRACK}, {4, "Beau Rivage", VERTEX_TRACK}, {6, "Massenet", VERTEX_TRACK},
    {7, "Sector 1 line (Casino)", VERTEX_SECTOR_LINE}, {9, "Mirabeau", VERTEX_TRACK},
    {11, "Grand Hotel hairpin", VERTEX_TRACK}, {13, "Portier", VERTEX_TRACK}, {15, "Tunnel", VERTEX_TRACK},
    {17, "Sector 2 line (chicane)", VERTEX_SECTOR_LINE}, {19, "Tabac", VERTEX_TRACK},
    {21, "Piscine", VERTEX_TRACK}, {24, "Pit entry (Rascasse)", VERTEX_PIT_ENTRY},
    {26, "Anthony Noghes", VERTEX_TRACK},
};

#define COUNT(array) ((int32_t)(sizeof(array) / sizeof((array)[0])))

static const CircuitSpec SPECS[CIRCUIT_COUNT] = {
    {0, "monza", "Monza (simplified layout)", "Italy", 5793, 53, 81000000, 900, 22500000, 300000,
     MONZA_OUTLINE, COUNT(MONZA_OUTLINE), MONZA_PIT, COUNT(MONZA_PIT), 27, 2,
     MONZA_CORNERS, COUNT(MONZA_CORNERS), {9, 19}},
    {1, "silverstone", "Silverstone (simplified layout)", "United Kingdom", 5891, 52, 88000000, 1150, 20000000, 600000,
     SILVERSTONE_OUTLINE, COUNT(SILVERSTONE_OUTLINE), SILVERSTONE_PIT, COUNT(SILVERSTONE_PIT), 26, 1,
     SILVERSTONE_CORNERS, COUNT(SILVERSTONE_CORNERS), {7, 19}},
    {2, "monaco", "Monaco (simplified layout)", "Monaco", 3337, 78, 73000000, 800, 19500000, 2200000,
     MONACO_OUTLINE, COUNT(MONACO_OUTLINE), MONACO_PIT, COUNT(MONACO_PIT), 24, 3,
     MONACO_CORNERS, COUNT(MONACO_CORNERS), {7, 17}},
};

const CircuitSpec *circuit_spec(int32_t id)
{
    return (id >= 0 && id < CIRCUIT_COUNT) ? &SPECS[id] : NULL;
}

const CircuitSpec *circuit_spec_by_key(const char *key)
{
    for (int32_t i = 0; i < CIRCUIT_COUNT; i++) {
        if (strcmp(SPECS[i].key, key) == 0) {
            return &SPECS[i];
        }
    }
    return NULL;
}

int64_t integer_sqrt(int64_t value)
{
    if (value <= 0) {
        return 0;
    }
    int64_t guess = value;
    int64_t next = (guess + 1) / 2;
    while (next < guess) {                   /* Newton's method on integers */
        guess = next;
        next = (guess + value / guess) / 2;
    }
    return guess;
}

static int64_t point_distance(CircuitPoint a, CircuitPoint b)
{
    int64_t dx = a.x - b.x;
    int64_t dy = a.y - b.y;
    return integer_sqrt((dx * dx + dy * dy) * 1000000);   /* in thousandths of a unit */
}

/* Distance in metres between two outline indices along the driving direction. */
static int32_t track_distance(const Circuit *circuit, int32_t from, int32_t to)
{
    int32_t total = circuit->outline_distance_m[circuit->spec->outline_count];
    int32_t d = circuit->outline_distance_m[to] - circuit->outline_distance_m[from];
    return d <= 0 ? d + total : d;
}

bool circuit_build(Circuit *circuit, const CircuitSpec *spec)
{
    memset(circuit, 0, sizeof *circuit);
    circuit->spec = spec;
    clist_init(&circuit->sectors);
    int32_t n = spec->outline_count;
    circuit->outline_distance_m = pitiq_calloc((size_t)n + 1, sizeof(int32_t));
    if (circuit->outline_distance_m == NULL) {
        return false;
    }

    /* Cumulative outline length, then scale to the real lap length in metres. */
    int64_t raw_total = 0;
    int64_t *raw = pitiq_calloc((size_t)n + 1, sizeof(int64_t));
    if (raw == NULL) {
        circuit_destroy(circuit);
        return false;
    }
    for (int32_t i = 1; i <= n; i++) {
        raw_total += point_distance(spec->outline[i - 1], spec->outline[i % n]);
        raw[i] = raw_total;
    }
    for (int32_t i = 0; i <= n; i++) {
        circuit->outline_distance_m[i] = (int32_t)(raw[i] * spec->length_m / raw_total);
    }
    pitiq_free(raw);

    /* Sectors: circular linked list. */
    int32_t bounds[SECTOR_COUNT + 1] = {0, spec->sector_end_index[0], spec->sector_end_index[1], n};
    for (int32_t s = 0; s < SECTOR_COUNT; s++) {
        Sector sector;
        memset(&sector, 0, sizeof sector);
        sector.index = s;
        sector.name[0] = 'S';
        sector.name[1] = (char)('1' + s);
        circuit->sector_start_m[s] = circuit->outline_distance_m[bounds[s]];
        circuit->sector_length_m[s] = circuit->outline_distance_m[bounds[s + 1]] - circuit->outline_distance_m[bounds[s]];
        sector.length_m = circuit->sector_length_m[s];
        sector.share_ppm = (int32_t)((int64_t)sector.length_m * 1000000 / spec->length_m);
        sector.end_vertex = -1;
        if (!clist_append(&circuit->sectors, sector)) {
            circuit_destroy(circuit);
            return false;
        }
    }
    /* Make the shares add up to exactly one million. */
    CListNode *last = circuit->sectors.last;
    last->sector.share_ppm = 1000000 - clist_first(&circuit->sectors)->sector.share_ppm
                           - clist_first(&circuit->sectors)->next->sector.share_ppm;

    /* Graph: one vertex per named point, then pit box and pit exit. */
    if (!graph_list_create(&circuit->graph, spec->corner_count + 2)) {
        circuit_destroy(circuit);
        return false;
    }
    for (int32_t c = 0; c < spec->corner_count; c++) {
        CircuitPoint p = spec->outline[spec->corners[c].outline_index];
        int32_t v = graph_list_add_vertex(&circuit->graph, spec->corners[c].name, spec->corners[c].kind, p.x, p.y);
        if (spec->corners[c].outline_index == 0) {
            circuit->start_vertex = v;
        }
        if (spec->corners[c].kind == VERTEX_PIT_ENTRY) {
            circuit->pit_entry_vertex = v;
        }
    }
    CircuitPoint box = spec->pit_lane[spec->pit_lane_count / 2];
    CircuitPoint exit_point = spec->pit_lane[spec->pit_lane_count - 1];
    circuit->pit_box_vertex = graph_list_add_vertex(&circuit->graph, "Pit box", VERTEX_PIT_BOX, box.x, box.y);
    circuit->pit_exit_vertex = graph_list_add_vertex(&circuit->graph, "Pit exit", VERTEX_PIT_EXIT, exit_point.x, exit_point.y);

    bool ok = true;
    int32_t merge_vertex = -1;
    for (int32_t c = 0; c < spec->corner_count; c++) {
        int32_t next = (c + 1) % spec->corner_count;   /* corners are listed in driving order */
        int32_t length = track_distance(circuit, spec->corners[c].outline_index, spec->corners[next].outline_index);
        ok = ok && graph_list_add_edge(&circuit->graph, c, next, length, EDGE_TRACK);
        if (spec->corners[c].outline_index == spec->pit_exit_index) {
            merge_vertex = c;
        }
    }
    int32_t pit_length = 0;
    for (int32_t i = 1; i < spec->pit_lane_count; i++) {
        pit_length += (int32_t)(point_distance(spec->pit_lane[i - 1], spec->pit_lane[i]) * spec->length_m / raw_total);
    }
    ok = ok && merge_vertex >= 0
        && graph_list_add_edge(&circuit->graph, circuit->pit_entry_vertex, circuit->pit_box_vertex, pit_length / 2, EDGE_PIT_LANE)
        && graph_list_add_edge(&circuit->graph, circuit->pit_box_vertex, circuit->pit_exit_vertex, pit_length - pit_length / 2, EDGE_PIT_LANE)
        && graph_list_add_edge(&circuit->graph, circuit->pit_exit_vertex, merge_vertex, 40, EDGE_PIT_LANE)
        && graph_matrix_from_list(&circuit->matrix, &circuit->graph);
    if (!ok) {
        circuit_destroy(circuit);
        return false;
    }

    /* Each sector ends at a sector-line vertex. */
    CListNode *node = clist_first(&circuit->sectors);
    for (int32_t s = 0; s < SECTOR_COUNT; s++) {
        int32_t end_index = s + 1 < SECTOR_COUNT ? spec->sector_end_index[s] : 0;
        for (int32_t c = 0; c < spec->corner_count; c++) {
            if (spec->corners[c].outline_index == end_index) {
                node->sector.end_vertex = c;
            }
        }
        node = node->next;
    }
    return true;
}

void circuit_destroy(Circuit *circuit)
{
    clist_destroy(&circuit->sectors);
    graph_list_destroy(&circuit->graph);
    graph_matrix_destroy(&circuit->matrix);
    pitiq_free(circuit->outline_distance_m);
    circuit->outline_distance_m = NULL;
}

static void write_points(JsonWriter *out, const CircuitPoint *points, int32_t count)
{
    json_begin_array(out);
    for (int32_t i = 0; i < count; i++) {
        json_begin_array(out);
        json_int(out, points[i].x);
        json_int(out, points[i].y);
        json_end_array(out);
    }
    json_end_array(out);
}

void circuit_to_json(const Circuit *circuit, JsonWriter *out)
{
    const CircuitSpec *spec = circuit->spec;
    json_begin_object(out);
    json_key_int(out, "id", spec->id);
    json_key_string(out, "key", spec->key);
    json_key_string(out, "name", spec->name);
    json_key_string(out, "country", spec->country);
    json_key_int(out, "lengthM", spec->length_m);
    json_key_int(out, "defaultLaps", spec->default_laps);
    json_key_int(out, "baseLapUs", spec->base_lap_us);
    json_key_int(out, "pitLaneUs", spec->pit_lane_us);
    json_key_int(out, "overtakeDifficultyUs", spec->overtake_difficulty_us);
    json_key_int(out, "abrasivenessPermille", spec->abrasiveness_permille);
    json_key(out, "outline");
    write_points(out, spec->outline, spec->outline_count);
    json_key(out, "outlineDistanceM");
    json_begin_array(out);
    for (int32_t i = 0; i <= spec->outline_count; i++) {
        json_int(out, circuit->outline_distance_m[i]);
    }
    json_end_array(out);
    json_key(out, "pitLane");
    write_points(out, spec->pit_lane, spec->pit_lane_count);
    json_key_int(out, "pitEntryIndex", spec->pit_entry_index);
    json_key_int(out, "pitExitIndex", spec->pit_exit_index);
    json_key(out, "sectors");
    json_begin_array(out);
    for (int32_t s = 0; s < SECTOR_COUNT; s++) {
        json_begin_object(out);
        json_key_int(out, "startM", circuit->sector_start_m[s]);
        json_key_int(out, "lengthM", circuit->sector_length_m[s]);
        json_end_object(out);
    }
    json_end_array(out);
    json_key(out, "sectorList");
    clist_to_json(&circuit->sectors, out);
    json_key(out, "graph");
    graph_list_to_json(&circuit->graph, out);
    json_key(out, "matrix");
    graph_matrix_to_json(&circuit->matrix, out);
    json_key_int(out, "startVertex", circuit->start_vertex);
    json_key_int(out, "pitEntryVertex", circuit->pit_entry_vertex);
    json_key_int(out, "pitBoxVertex", circuit->pit_box_vertex);
    json_key_int(out, "pitExitVertex", circuit->pit_exit_vertex);
    json_end_object(out);
}
