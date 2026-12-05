/*
 * graph_matrix.h — the same circuit graph as an ADJACENCY MATRIX.
 *
 * weights[from * V + to] holds the edge length in metres, or 0 if there is
 * no edge. Checking one edge is O(1); listing a vertex's neighbours means
 * scanning a whole row, O(V). Space is O(V^2) whatever the number of edges.
 *
 * The matrix is built from an adjacency-list graph so both views always
 * describe exactly the same circuit. Ownership: owns the weights array.
 */
#ifndef PITIQ_DSA_GRAPH_MATRIX_H
#define PITIQ_DSA_GRAPH_MATRIX_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/dsa/graph_list.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct GraphMatrix {
    int32_t   *weights;      /* V * V entries, row-major */
    int32_t    vertex_count;
    OpCounters counters;
} GraphMatrix;

bool    graph_matrix_create(GraphMatrix *matrix, int32_t vertex_count);   /* calloc: all zero */
bool    graph_matrix_from_list(GraphMatrix *matrix, const GraphList *graph);
void    graph_matrix_destroy(GraphMatrix *matrix);
void    graph_matrix_set(GraphMatrix *matrix, int32_t from, int32_t to, int32_t length_m);  /* O(1) */
int32_t graph_matrix_get(GraphMatrix *matrix, int32_t from, int32_t to);                    /* O(1) */
void    graph_matrix_to_json(const GraphMatrix *matrix, JsonWriter *out);

#endif
