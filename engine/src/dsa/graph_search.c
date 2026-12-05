#include "pitiq/dsa/graph_search.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/array_stack.h"
#include "pitiq/dsa/simple_queue.h"

#include <stddef.h>

bool search_result_create(SearchResult *result, int32_t vertex_count)
{
    result->vertex_count = vertex_count;
    result->visited_count = 0;
    counters_reset(&result->counters);
    result->order = pitiq_calloc((size_t)vertex_count, sizeof(int32_t));
    result->parent = pitiq_calloc((size_t)vertex_count, sizeof(int32_t));
    result->distance = pitiq_calloc((size_t)vertex_count, sizeof(int32_t));
    result->frontier_log = pitiq_calloc((size_t)vertex_count, sizeof(int32_t));
    if (result->order == NULL || result->parent == NULL || result->distance == NULL || result->frontier_log == NULL) {
        search_result_destroy(result);
        return false;
    }
    return true;
}

void search_result_destroy(SearchResult *result)
{
    pitiq_free(result->order);
    pitiq_free(result->parent);
    pitiq_free(result->distance);
    pitiq_free(result->frontier_log);
    result->order = NULL;
    result->parent = NULL;
    result->distance = NULL;
    result->frontier_log = NULL;
}

static void reset_result(SearchResult *result)
{
    result->visited_count = 0;
    counters_reset(&result->counters);
    for (int32_t v = 0; v < result->vertex_count; v++) {
        result->parent[v] = -1;
        result->distance[v] = -1;
    }
}

/* Neighbour list of vertex v, whichever representation is used. Writes the
   neighbours in increasing id into `out` and returns how many. */
/* @lab:begin graph_neighbours */
static int32_t neighbours_list(const GraphList *graph, int32_t v, int32_t *out, OpCounters *counters)
{
    int32_t count = 0;
    for (const GraphEdge *edge = graph->vertices[v].edges; edge != NULL; edge = edge->next) {
        counters->node_visits++;
        out[count] = edge->to;
        count++;
    }
    return count;
}

static int32_t neighbours_matrix(const GraphMatrix *matrix, int32_t v, int32_t *out, OpCounters *counters)
{
    int32_t count = 0;
    for (int32_t to = 0; to < matrix->vertex_count; to++) {
        counters->node_visits++;               /* every cell of the row is read */
        if (matrix->weights[v * matrix->vertex_count + to] != 0) {
            out[count] = to;
            count++;
        }
    }
    return count;
}
/* @lab:end */

/* Number of edges, for sizing the DFS stack: every push after the first
   follows a distinct edge, so E + 1 slots are always enough. */
static int32_t edge_total(const GraphList *graph, const GraphMatrix *matrix, int32_t vertex_count)
{
    if (graph != NULL) {
        return graph->edge_count;
    }
    int32_t edges = 0;
    for (int64_t cell = 0; cell < (int64_t)vertex_count * vertex_count; cell++) {
        edges += matrix->weights[cell] != 0;
    }
    return edges;
}

/* @lab:begin graph_bfs */
static bool bfs(const GraphList *graph, const GraphMatrix *matrix, int32_t vertex_count,
                int32_t start, SearchResult *result)
{
    SimpleQueue queue;
    if (result->vertex_count < vertex_count) {
        return false;                          /* result arrays too small for this graph */
    }
    int32_t *neighbours = pitiq_malloc(sizeof(int32_t) * (size_t)vertex_count);
    if (neighbours == NULL || !simple_queue_create(&queue, vertex_count)) {
        pitiq_free(neighbours);
        return false;
    }
    reset_result(result);
    result->distance[start] = 0;               /* distance >= 0 means "discovered" */
    simple_queue_enqueue(&queue, queue_item_value(start, 0));

    QueueItem item;
    while (simple_queue_dequeue(&queue, &item)) {
        int32_t v = item.value;
        result->order[result->visited_count] = v;   /* visit in FIFO order */
        int32_t count = graph != NULL ? neighbours_list(graph, v, neighbours, &result->counters)
                                      : neighbours_matrix(matrix, v, neighbours, &result->counters);
        for (int32_t i = 0; i < count; i++) {
            int32_t w = neighbours[i];
            result->counters.comparisons++;
            if (result->distance[w] == -1) {        /* first time we see w */
                result->distance[w] = result->distance[v] + 1;
                result->parent[w] = v;
                simple_queue_enqueue(&queue, queue_item_value(w, 0));
            }
        }
        result->frontier_log[result->visited_count] = simple_queue_size(&queue);
        result->visited_count++;
    }
    simple_queue_destroy(&queue);
    pitiq_free(neighbours);
    return true;
}
/* @lab:end */

/* @lab:begin graph_dfs */
static bool dfs(const GraphList *graph, const GraphMatrix *matrix, int32_t vertex_count,
                int32_t start, SearchResult *result)
{
    ArrayStack stack;
    if (result->vertex_count < vertex_count) {
        return false;                          /* result arrays too small for this graph */
    }
    int32_t *neighbours = pitiq_malloc(sizeof(int32_t) * (size_t)vertex_count);
    bool *visited = pitiq_calloc((size_t)vertex_count, sizeof(bool));
    /* A vertex can be pushed once per incoming edge, so the stack never holds
       more than E + 1 items: O(V + E) space in all. */
    if (neighbours == NULL || visited == NULL ||
        !array_stack_create(&stack, edge_total(graph, matrix, vertex_count) + 1)) {
        pitiq_free(neighbours);
        pitiq_free(visited);
        return false;
    }
    reset_result(result);
    StackItem item = stack_item_value(start);
    item.depth = 0;
    array_stack_push(&stack, item);

    while (array_stack_pop(&stack, &item)) {
        int32_t v = item.value;
        result->counters.comparisons++;
        if (visited[v]) {
            continue;                              /* reached again by another path */
        }
        visited[v] = true;
        result->parent[v] = item.parent;           /* the edge that first reached v */
        result->order[result->visited_count] = v;
        result->distance[v] = item.depth;
        int32_t count = graph != NULL ? neighbours_list(graph, v, neighbours, &result->counters)
                                      : neighbours_matrix(matrix, v, neighbours, &result->counters);
        /* Push in reverse so the smallest id is popped (visited) first. */
        for (int32_t i = count - 1; i >= 0; i--) {
            int32_t w = neighbours[i];
            if (!visited[w]) {
                StackItem next = stack_item_value(w);
                next.parent = v;
                next.depth = item.depth + 1;
                array_stack_push(&stack, next);
            }
        }
        result->frontier_log[result->visited_count] = array_stack_size(&stack);
        result->visited_count++;
    }
    array_stack_destroy(&stack);
    pitiq_free(neighbours);
    pitiq_free(visited);
    return true;
}
/* @lab:end */

bool graph_bfs_list(const GraphList *graph, int32_t start, SearchResult *result)
{
    return start >= 0 && start < graph->vertex_count && bfs(graph, NULL, graph->vertex_count, start, result);
}

bool graph_dfs_list(const GraphList *graph, int32_t start, SearchResult *result)
{
    return start >= 0 && start < graph->vertex_count && dfs(graph, NULL, graph->vertex_count, start, result);
}

bool graph_bfs_matrix(const GraphMatrix *matrix, int32_t start, SearchResult *result)
{
    return start >= 0 && start < matrix->vertex_count && bfs(NULL, matrix, matrix->vertex_count, start, result);
}

bool graph_dfs_matrix(const GraphMatrix *matrix, int32_t start, SearchResult *result)
{
    return start >= 0 && start < matrix->vertex_count && dfs(NULL, matrix, matrix->vertex_count, start, result);
}

bool graph_reachable(const GraphList *graph, int32_t from, int32_t to)
{
    if (to < 0 || to >= graph->vertex_count) {
        return false;
    }
    SearchResult result;
    if (!search_result_create(&result, graph->vertex_count)) {
        return false;
    }
    bool reachable = graph_bfs_list(graph, from, &result) && result.distance[to] >= 0;
    search_result_destroy(&result);
    return reachable;
}

void search_result_to_json(const SearchResult *result, JsonWriter *out)
{
    json_begin_object(out);
    json_key_int(out, "visitedCount", result->visited_count);
    json_key(out, "order");
    json_begin_array(out);
    for (int32_t i = 0; i < result->visited_count; i++) {
        json_int(out, result->order[i]);
    }
    json_end_array(out);
    json_key(out, "frontier");
    json_begin_array(out);
    for (int32_t i = 0; i < result->visited_count; i++) {
        json_int(out, result->frontier_log[i]);
    }
    json_end_array(out);
    json_key(out, "parent");
    json_begin_array(out);
    for (int32_t v = 0; v < result->vertex_count; v++) {
        json_int(out, result->parent[v]);
    }
    json_end_array(out);
    json_key(out, "distance");
    json_begin_array(out);
    for (int32_t v = 0; v < result->vertex_count; v++) {
        json_int(out, result->distance[v]);
    }
    json_end_array(out);
    json_key_int(out, "nodeVisits", result->counters.node_visits);
    json_end_object(out);
}
