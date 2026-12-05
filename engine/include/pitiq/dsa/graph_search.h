/*
 * graph_search.h — BREADTH-FIRST and DEPTH-FIRST SEARCH on the circuit graph.
 *
 * BFS uses a QUEUE: it visits every vertex 1 edge away, then 2 edges away,
 * and so on, so it also finds the fewest-edges distance from the start.
 * DFS uses a STACK: it follows one path as far as it goes, then backtracks.
 * Neighbours are always taken in increasing vertex id, so the visit order
 * is the same in C, in the web page and in the tests.
 *
 * Both work on the adjacency list (O(V + E)) and on the adjacency matrix
 * (O(V^2), because every row is scanned).
 *
 * Use in PitIQ: checking that the pit exit can be reached from the pit
 * entry and that every corner is connected, and the Circuit Explorer
 * animations.
 */
#ifndef PITIQ_DSA_GRAPH_SEARCH_H
#define PITIQ_DSA_GRAPH_SEARCH_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/dsa/graph_list.h"
#include "pitiq/dsa/graph_matrix.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct SearchResult {
    int32_t   *order;        /* vertices in visiting order (vertex_count entries) */
    int32_t   *parent;       /* parent[v] in the search tree, -1 for start/unreached */
    int32_t   *distance;     /* BFS: edges from start; DFS: depth; -1 if unreached */
    int32_t    visited_count;
    int32_t    vertex_count;
    int32_t   *frontier_log; /* frontier size after each visit (queue or stack length) */
    OpCounters counters;
} SearchResult;

bool search_result_create(SearchResult *result, int32_t vertex_count);
void search_result_destroy(SearchResult *result);

bool graph_bfs_list(const GraphList *graph, int32_t start, SearchResult *result);
bool graph_dfs_list(const GraphList *graph, int32_t start, SearchResult *result);
bool graph_bfs_matrix(const GraphMatrix *matrix, int32_t start, SearchResult *result);
bool graph_dfs_matrix(const GraphMatrix *matrix, int32_t start, SearchResult *result);
bool graph_reachable(const GraphList *graph, int32_t from, int32_t to);   /* via BFS */

void search_result_to_json(const SearchResult *result, JsonWriter *out);

#endif
