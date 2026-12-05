#include "pitiq/dsa/graph_matrix.h"

#include "pitiq/core/memory.h"

#include <stddef.h>

bool graph_matrix_create(GraphMatrix *matrix, int32_t vertex_count)
{
    counters_reset(&matrix->counters);
    matrix->vertex_count = 0;
    matrix->weights = pitiq_calloc((size_t)vertex_count * (size_t)vertex_count, sizeof(int32_t));
    if (matrix->weights == NULL) {
        return false;
    }
    matrix->vertex_count = vertex_count;
    matrix->counters.allocations++;
    return true;
}

bool graph_matrix_from_list(GraphMatrix *matrix, const GraphList *graph)
{
    if (!graph_matrix_create(matrix, graph->vertex_count)) {
        return false;
    }
    for (int32_t from = 0; from < graph->vertex_count; from++) {
        for (const GraphEdge *edge = graph->vertices[from].edges; edge != NULL; edge = edge->next) {
            graph_matrix_set(matrix, from, edge->to, edge->length_m);
        }
    }
    return true;
}

void graph_matrix_destroy(GraphMatrix *matrix)
{
    pitiq_free(matrix->weights);
    matrix->weights = NULL;
    matrix->vertex_count = 0;
}

void graph_matrix_set(GraphMatrix *matrix, int32_t from, int32_t to, int32_t length_m)
{
    matrix->weights[from * matrix->vertex_count + to] = length_m;
}

int32_t graph_matrix_get(GraphMatrix *matrix, int32_t from, int32_t to)
{
    matrix->counters.node_visits++;
    return matrix->weights[from * matrix->vertex_count + to];
}

void graph_matrix_to_json(const GraphMatrix *matrix, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "graph_matrix");
    json_key_int(out, "vertexCount", matrix->vertex_count);
    json_key(out, "rows");
    json_begin_array(out);
    for (int32_t from = 0; from < matrix->vertex_count; from++) {
        json_begin_array(out);
        for (int32_t to = 0; to < matrix->vertex_count; to++) {
            json_int(out, matrix->weights[from * matrix->vertex_count + to]);
        }
        json_end_array(out);
    }
    json_end_array(out);
    json_end_object(out);
}
