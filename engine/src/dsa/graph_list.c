#include "pitiq/dsa/graph_list.h"

#include "pitiq/core/memory.h"

#include <stddef.h>
#include <string.h>

bool graph_list_create(GraphList *graph, int32_t capacity)
{
    graph->vertex_count = 0;
    graph->edge_count = 0;
    graph->capacity = 0;
    counters_reset(&graph->counters);
    graph->vertices = pitiq_calloc((size_t)capacity, sizeof(GraphVertex));
    if (graph->vertices == NULL) {
        return false;
    }
    graph->capacity = capacity;
    graph->counters.allocations++;
    return true;
}

void graph_list_destroy(GraphList *graph)
{
    for (int32_t v = 0; v < graph->vertex_count; v++) {
        GraphEdge *edge = graph->vertices[v].edges;
        while (edge != NULL) {
            GraphEdge *next = edge->next;
            pitiq_free(edge);
            graph->counters.frees++;
            edge = next;
        }
    }
    pitiq_free(graph->vertices);
    graph->vertices = NULL;
    graph->vertex_count = 0;
    graph->edge_count = 0;
    graph->capacity = 0;
}

int32_t graph_list_add_vertex(GraphList *graph, const char *name, VertexKind kind, int32_t x, int32_t y)
{
    if (graph->vertex_count == graph->capacity) {
        return -1;
    }
    GraphVertex *vertex = &graph->vertices[graph->vertex_count];
    strncpy(vertex->name, name, VERTEX_NAME_LENGTH - 1);
    vertex->name[VERTEX_NAME_LENGTH - 1] = '\0';
    vertex->kind = kind;
    vertex->x_permille = x;
    vertex->y_permille = y;
    vertex->edges = NULL;
    vertex->out_degree = 0;
    graph->vertex_count++;
    return graph->vertex_count - 1;
}

/* @lab:begin graph_list_add_edge */
bool graph_list_add_edge(GraphList *graph, int32_t from, int32_t to, int32_t length_m, EdgeKind kind)
{
    /* A length of 0 means "no edge" in the matrix form, so it is refused here
       too; both representations must describe the same graph. */
    if (from < 0 || from >= graph->vertex_count || to < 0 || to >= graph->vertex_count || length_m <= 0) {
        return false;
    }
    /* Find the place in the vertex's edge list, kept sorted by `to`.
       A second edge from -> to (a parallel edge) is refused: this is a simple
       graph, and the searches rely on out-degree <= V. */
    GraphEdge **link = &graph->vertices[from].edges;
    while (*link != NULL && (*link)->to < to) {
        link = &(*link)->next;
    }
    if (*link != NULL && (*link)->to == to) {
        return false;
    }
    GraphEdge *edge = pitiq_malloc(sizeof *edge);
    if (edge == NULL) {
        return false;
    }
    graph->counters.allocations++;
    edge->to = to;
    edge->length_m = length_m;
    edge->kind = kind;
    edge->next = *link;
    *link = edge;
    graph->counters.pointer_writes += 2;
    graph->vertices[from].out_degree++;
    graph->edge_count++;
    return true;
}
/* @lab:end */

bool graph_list_has_edge(GraphList *graph, int32_t from, int32_t to)
{
    if (from < 0 || from >= graph->vertex_count) {
        return false;
    }
    for (const GraphEdge *edge = graph->vertices[from].edges; edge != NULL; edge = edge->next) {
        graph->counters.node_visits++;
        if (edge->to == to) {
            return true;
        }
    }
    return false;
}

const char *vertex_kind_name(VertexKind kind)
{
    switch (kind) {
    case VERTEX_TRACK:       return "track";
    case VERTEX_SECTOR_LINE: return "sector_line";
    case VERTEX_PIT_ENTRY:   return "pit_entry";
    case VERTEX_PIT_BOX:     return "pit_box";
    case VERTEX_PIT_EXIT:    return "pit_exit";
    default:                 return "unknown";
    }
}

void graph_list_to_json(const GraphList *graph, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "graph_list");
    json_key_int(out, "vertexCount", graph->vertex_count);
    json_key_int(out, "edgeCount", graph->edge_count);
    json_key(out, "vertices");
    json_begin_array(out);
    for (int32_t v = 0; v < graph->vertex_count; v++) {
        const GraphVertex *vertex = &graph->vertices[v];
        json_begin_object(out);
        json_key_int(out, "id", v);
        json_key_string(out, "name", vertex->name);
        json_key_string(out, "type", vertex_kind_name(vertex->kind));
        json_key_int(out, "x", vertex->x_permille);
        json_key_int(out, "y", vertex->y_permille);
        json_key(out, "edges");
        json_begin_array(out);
        for (const GraphEdge *edge = vertex->edges; edge != NULL; edge = edge->next) {
            json_begin_object(out);
            json_key_int(out, "to", edge->to);
            json_key_int(out, "lengthM", edge->length_m);
            json_key_string(out, "type", edge->kind == EDGE_TRACK ? "track" : "pit_lane");
            json_end_object(out);
        }
        json_end_array(out);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}
