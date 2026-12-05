/*
 * graph_list.h — DIRECTED GRAPH stored as ADJACENCY LISTS: the circuit map.
 *
 * Vertices are points on the circuit (sector lines, corners, pit entry,
 * pit box, pit exit). Each vertex keeps a singly linked list of the edges
 * that leave it, sorted by destination vertex id, so traversals always
 * visit neighbours in the same order.
 *
 *   [0 Start/finish] -> 1 -> 9(pit entry)
 *   [1 Turn 1]       -> 2
 *   ...
 *
 * Space O(V + E). Listing a vertex's neighbours costs O(its degree).
 * Ownership: owns the vertex array and every edge node.
 */
#ifndef PITIQ_DSA_GRAPH_LIST_H
#define PITIQ_DSA_GRAPH_LIST_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"

#include <stdbool.h>
#include <stdint.h>

#define VERTEX_NAME_LENGTH 24

typedef enum VertexKind {
    VERTEX_TRACK = 0,       /* a corner or point on the racing line */
    VERTEX_SECTOR_LINE = 1, /* timing line at the end of a sector */
    VERTEX_PIT_ENTRY = 2,
    VERTEX_PIT_BOX = 3,
    VERTEX_PIT_EXIT = 4
} VertexKind;

typedef enum EdgeKind {
    EDGE_TRACK = 0,
    EDGE_PIT_LANE = 1
} EdgeKind;

typedef struct GraphEdge {
    int32_t           to;
    int32_t           length_m;
    EdgeKind          kind;
    struct GraphEdge *next;
} GraphEdge;

typedef struct GraphVertex {
    char       name[VERTEX_NAME_LENGTH];
    VertexKind kind;
    int32_t    x_permille;   /* position for drawing, 0..1000 */
    int32_t    y_permille;
    GraphEdge *edges;        /* sorted by `to` */
    int32_t    out_degree;
} GraphVertex;

typedef struct GraphList {
    GraphVertex *vertices;
    int32_t      vertex_count;
    int32_t      capacity;
    int32_t      edge_count;
    OpCounters   counters;
} GraphList;

bool    graph_list_create(GraphList *graph, int32_t capacity);
void    graph_list_destroy(GraphList *graph);
int32_t graph_list_add_vertex(GraphList *graph, const char *name, VertexKind kind, int32_t x, int32_t y); /* -1 if full */
bool    graph_list_add_edge(GraphList *graph, int32_t from, int32_t to, int32_t length_m, EdgeKind kind); /* O(degree) */
bool    graph_list_has_edge(GraphList *graph, int32_t from, int32_t to);                 /* O(degree) */
const char *vertex_kind_name(VertexKind kind);
void    graph_list_to_json(const GraphList *graph, JsonWriter *out);

#endif
