/* print_structures.c — text drawings of the engine's data structures. */
#include "cli.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/graph_search.h"
#include "pitiq/dsa/traversal.h"
#include "pitiq/model/tyre_model.h"

#include <inttypes.h>
#include <string.h>

/* floor(log2(value)) for value >= 1, plain ISO C. */
static int32_t floor_log2(int32_t value)
{
    int32_t result = 0;
    while (value > 1) {
        value /= 2;
        result++;
    }
    return result;
}

void format_time(int64_t us, char *out, size_t size)
{
    if (us < 0) {
        snprintf(out, size, "-");
        return;
    }
    int64_t ms = us / 1000;
    if (ms >= 60000) {
        snprintf(out, size, "%" PRId64 ":%02" PRId64 ".%03" PRId64, ms / 60000, (ms / 1000) % 60, ms % 1000);
    } else {
        snprintf(out, size, "%" PRId64 ".%03" PRId64, ms / 1000, ms % 1000);
    }
}

static const char *flag_text(const Race *race)
{
    if (race->finished) return "FINISHED";
    if (race->chequered) return "CHEQUERED FLAG";
    if (race->neutral == NEUTRAL_SC) return "SAFETY CAR";
    if (race->neutral == NEUTRAL_VSC) return "VIRTUAL SAFETY CAR";
    return "GREEN";
}

static void print_row(const Race *race, const Driver *d, int32_t position)
{
    char gap[24], interval[24], last[24], best[24];
    int32_t down = race_laps_down(race, d);
    if (d->status == DRIVER_RETIRED) {
        snprintf(gap, sizeof gap, "OUT L%d", (int)d->retired_on_lap);
        snprintf(interval, sizeof interval, "-");
    } else if (down > 0) {
        snprintf(gap, sizeof gap, "+%d lap%s", (int)down, down > 1 ? "s" : "");
        snprintf(interval, sizeof interval, "-");
    } else {
        format_time(race_gap_to_leader_us(race, d), gap, sizeof gap);
        format_time(race_interval_us(race, d), interval, sizeof interval);
    }
    format_time(d->last_lap_us, last, sizeof last);
    format_time(d->best_lap_us, best, sizeof best);
    printf("%3d  %-4s %-18s %-22s %4d %11s %9s  %c %3d  %d  %9s %9s %s%s\n", (int)position, d->code, d->name,
           race->teams[d->team_id].name, (int)d->laps_completed, gap, interval, compound_letter(d->tyre.compound),
           (int)d->tyre.age_laps, (int)d->pit_history.size, last, best, driver_status_name(d->status),
           d->in_pit_lane ? " (pit lane)" : "");
}

void print_standings(const Race *race)
{
    char clock[24];
    format_time(race->clock_us, clock, sizeof clock);
    printf("\n%s  |  lap %d of %d  |  %s  |  weather %s  |  race time %s  |  seed %" PRIu64 "\n",
           race->circuit.spec->name, (int)race->leader_laps, (int)race->config.laps, flag_text(race),
           weather_name(race->weather), clock, race->config.seed);
    printf("Pos  Code Driver             Team                   Laps         Gap  Interval  T Age St   Last lap  Best lap\n");
    int32_t position = 1;
    for (const DListNode *node = race->standings.head; node != NULL; node = node->next) {
        print_row(race, node->driver, position++);
    }
    for (int32_t i = race->retired_count - 1; i >= 0; i--) {
        print_row(race, &race->drivers[race->retired_order[i]], position++);
    }
    printf("\nDoubly linked list (head to tail, %d nodes):\n  head <-> ", (int)race->standings.size);
    int32_t shown = 0;
    for (const DListNode *node = race->standings.head; node != NULL; node = node->next) {
        printf("[%s] %s", node->driver->code, node->next != NULL ? "<-> " : "");
        if (++shown % 10 == 0 && node->next != NULL) {
            printf("\n          ");
        }
    }
    printf("<- tail\n  pointer writes so far: %" PRId64 "   (each overtake = 1 adjacent swap, O(1))\n",
           race->standings.counters.pointer_writes);
}

void print_pit_history(const Race *race, const Driver *driver)
{
    (void)race;
    printf("\nPit stops of %s (%s) — singly linked list, %d node(s)\n", driver->code, driver->name,
           (int)driver->pit_history.size);
    printf("  head -> ");
    for (const SListNode *node = driver->pit_history.head; node != NULL; node = node->next) {
        printf("[lap %d %c->%c] -> ", (int)node->stop.lap, compound_letter(node->stop.tyre_off),
               compound_letter(node->stop.tyre_on));
    }
    printf("NULL\n");
    for (const SListNode *node = driver->pit_history.head; node != NULL; node = node->next) {
        char stationary[24], loss[24];
        format_time(node->stop.stationary_us, stationary, sizeof stationary);
        format_time(node->stop.total_loss_us, loss, sizeof loss);
        printf("  lap %2d: %s (%d laps old) -> %s, stationary %s s, total loss %s s%s\n", (int)node->stop.lap,
               compound_name(node->stop.tyre_off), (int)node->stop.tyre_off_age, compound_name(node->stop.tyre_on),
               stationary, loss, node->stop.conditions == NEUTRAL_SC ? " under safety car" :
               (node->stop.conditions == NEUTRAL_VSC ? " under VSC" : ""));
    }
    printf("  Plan: ");
    for (int32_t i = 0; i < driver->plan.stint_count; i++) {
        printf("%s%s to lap %d", i == 0 ? "" : ", then ", compound_name(driver->plan.stints[i].compound),
               (int)driver->plan.stints[i].end_lap);
    }
    printf("\n");
}

void print_event_queue(const Race *race, bool show_heap)
{
    const BinaryHeap *heap = &race->events.heap;
    printf("\nPending race events: %d (priority queue = binary min-heap; key = time, class, car, sequence)\n",
           (int)heap->size);
    /* Pop order without disturbing the race: copy the items into a new heap. */
    BinaryHeap copy;
    if (!binary_heap_create(&copy, HEAP_MIN, heap->size + 1, 0) || !binary_heap_build(&copy, heap->items, heap->size)) {
        printf("  (out of memory)\n");
        binary_heap_destroy(&copy);
        return;
    }
    printf("  Next out of the queue:\n");
    HeapItem item;
    for (int32_t i = 0; i < 12 && binary_heap_extract(&copy, &item); i++) {
        const RaceEvent *event = &race->event_pool.slots[item.payload];
        char when[24];
        format_time(item.primary, when, sizeof when);
        printf("   %2d. t=%-10s %-12s %-5s class %d seq %u  (pool slot %d)\n", (int)i + 1, when,
               event->type == EVENT_RACE_CONTROL ? race_control_action_name(event->action) : race_event_type_name(event->type),
               event->car_id >= 0 ? race->drivers[event->car_id].code : "-", (int)item.secondary,
               (unsigned)item.sequence, (int)item.payload);
    }
    binary_heap_destroy(&copy);
    if (show_heap) {
        printf("  Heap array (index: time) — parent(i) = (i-1)/2:\n");
        int32_t level_start = 0;
        int32_t level_size = 1;
        while (level_start < heap->size) {
            printf("   level %d: ", (int)floor_log2(level_start + 1));
            for (int32_t i = level_start; i < level_start + level_size && i < heap->size; i++) {
                char when[24];
                format_time(heap->items[i].primary, when, sizeof when);
                printf("[%d:%s] ", (int)i, when);
            }
            printf("\n");
            level_start += level_size;
            level_size *= 2;
        }
        printf("  comparisons so far %" PRId64 ", element moves %" PRId64 "\n", heap->counters.comparisons,
               heap->counters.element_moves);
    }
}

void print_sectors(const Race *race)
{
    const CList *list = &race->circuit.sectors;
    printf("\nSectors of %s — circular linked list (last->next is the first)\n  ", race->circuit.spec->name);
    const CListNode *node = clist_first(list);
    for (int32_t i = 0; i < list->size; i++) {
        printf("[%s %d m] -> ", node->sector.name, (int)node->sector.length_m);
        node = node->next;
    }
    printf("(back to %s)\n", clist_first(list)->sector.name);
    printf("  advances so far: %" PRId64 " (one per car per sector)\n", list->counters.node_visits);
}

void print_telemetry(const Driver *driver)
{
    const CircularQueue *queue = &driver->telemetry;
    printf("\nTelemetry of %s — circular queue, capacity %d, front %d, count %d, overwritten %d\n", driver->code,
           (int)queue->capacity, (int)queue->front, (int)queue->count, (int)queue->overwritten);
    for (int32_t slot = 0; slot < queue->capacity; slot++) {
        int32_t distance = (slot - queue->front + queue->capacity) % queue->capacity;
        if (distance < queue->count) {
            char t[24];
            format_time(queue->items[slot].time_us, t, sizeof t);
            printf("  slot %2d: S%d %s%s\n", (int)slot, (int)queue->items[slot].value + 1, t,
                   distance == 0 ? "   <- front (oldest)" : (distance == queue->count - 1 ? "   <- rear (newest)" : ""));
        } else {
            printf("  slot %2d: empty\n", (int)slot);
        }
    }
}

/* In-order traversal prints laps fastest first (sorted, because it is a search tree). */
static void print_fastest_bst(const Race *race, const BstNode *node, int32_t *remaining)
{
    if (node == NULL || *remaining <= 0) {
        return;
    }
    print_fastest_bst(race, node->left, remaining);
    if (*remaining > 0) {
        char t[24];
        format_time(node->record.lap_time_us, t, sizeof t);
        printf("    %s  %s lap %d\n", t, race->drivers[node->record.driver_id].code, (int)node->record.lap);
        (*remaining)--;
    }
    print_fastest_bst(race, node->right, remaining);
}

static void print_fastest_avl(const Race *race, const AvlNode *node, int32_t *remaining)
{
    if (node == NULL || *remaining <= 0) {
        return;
    }
    print_fastest_avl(race, node->left, remaining);
    if (*remaining > 0) {
        char t[24];
        format_time(node->record.lap_time_us, t, sizeof t);
        printf("    %s  %s lap %d   (node height %d)\n", t, race->drivers[node->record.driver_id].code,
               (int)node->record.lap, (int)node->height);
        (*remaining)--;
    }
    print_fastest_avl(race, node->right, remaining);
}

void print_bst(const Race *race)
{
    int32_t ids[12];
    const Bst *tree = &race->lap_bst;
    printf("\nLap records — binary search tree: %d laps, height %d (a balanced tree would be ~%d)\n",
           (int)tree->size, (int)bst_height(tree->root), (int)(tree->size > 0 ? floor_log2(tree->size) + 1 : 0));
    const BstNode *node = tree->root;
    while (node != NULL && node->left != NULL) {
        node = node->left;
    }
    if (node != NULL) {
        char t[24];
        format_time(node->record.lap_time_us, t, sizeof t);
        printf("  fastest lap (leftmost node): %s by %s on lap %d\n", t, race->drivers[node->record.driver_id].code,
               (int)node->record.lap);
    }
    int32_t remaining = 5;
    printf("  in-order traversal (fastest five):\n");
    print_fastest_bst(race, tree->root, &remaining);
    int32_t n = bst_traverse(tree, TRAVERSAL_LEVELORDER, ids, 12, NULL);
    printf("  level-order: %d node ids visited first:", (int)n);
    for (int32_t i = 0; i < n; i++) {
        printf(" %d", (int)ids[i]);
    }
    printf("\n");
    printf("  comparisons so far %" PRId64 "\n", tree->counters.comparisons);
}

void print_avl(const Race *race)
{
    int32_t ids[12];
    const Avl *tree = &race->lap_avl;
    printf("\nLap records — AVL tree: %d laps, height %d; rotations LL %d, RR %d, LR %d, RL %d\n", (int)tree->size,
           (int)avl_height(tree->root), (int)tree->rotations_ll, (int)tree->rotations_rr, (int)tree->rotations_lr,
           (int)tree->rotations_rl);
    int32_t remaining = 5;
    printf("  in-order traversal (fastest five):\n");
    print_fastest_avl(race, tree->root, &remaining);
    int32_t n = avl_traverse(tree, TRAVERSAL_LEVELORDER, ids, 12, NULL);
    printf("  level-order: %d node ids visited first:", (int)n);
    for (int32_t i = 0; i < n; i++) {
        printf(" %d", (int)ids[i]);
    }
    printf("\n");
    printf("  comparisons so far %" PRId64 " (BST so far: %" PRId64 ")\n", tree->counters.comparisons,
           race->lap_bst.counters.comparisons);
}

void print_driver_hash(const Race *race)
{
    const ChainedHash *table = &race->driver_index;
    printf("\nDriver lookup — hash table with separate chaining: %d keys in %d buckets (load %.2f), %d rehash(es)\n",
           (int)table->size, (int)table->bucket_count, (double)table->size / table->bucket_count, (int)table->rehash_count);
    for (int32_t b = 0; b < table->bucket_count; b++) {
        printf("  bucket %2d: ", (int)b);
        for (const ChainEntry *entry = table->buckets[b]; entry != NULL; entry = entry->next) {
            printf("[%s] -> ", entry->key);
        }
        printf("NULL\n");
    }
}

void print_team_hash(const Race *race)
{
    const OpenHash *table = &race->team_index;
    printf("\nTeam lookup — open addressing (linear probing): %d keys, capacity %d, %d tombstone(s)\n",
           (int)table->size, (int)table->capacity, (int)table->tombstones);
    for (int32_t i = 0; i < table->capacity; i++) {
        const OpenSlot *slot = &table->slots[i];
        if (slot->state == SLOT_OCCUPIED) {
            printf("  slot %2d: %-4s (home slot %u)\n", (int)i, slot->key, (unsigned)(hash_fnv1a(slot->key) % (uint32_t)table->capacity));
        } else {
            printf("  slot %2d: %s\n", (int)i, slot->state == SLOT_EMPTY ? "empty" : "deleted");
        }
    }
}

void print_graph(const Race *race)
{
    const GraphList *graph = &race->circuit.graph;
    printf("\nCircuit graph — adjacency list: %d vertices, %d directed edges\n", (int)graph->vertex_count, (int)graph->edge_count);
    for (int32_t v = 0; v < graph->vertex_count; v++) {
        printf("  %2d %-26s [%s] ->", (int)v, graph->vertices[v].name, vertex_kind_name(graph->vertices[v].kind));
        for (const GraphEdge *edge = graph->vertices[v].edges; edge != NULL; edge = edge->next) {
            printf(" %d (%d m%s)", (int)edge->to, (int)edge->length_m, edge->kind == EDGE_PIT_LANE ? ", pit lane" : "");
        }
        printf("\n");
    }
}

void print_matrix(const Race *race)
{
    const GraphMatrix *matrix = &race->circuit.matrix;
    printf("\nCircuit graph — adjacency matrix (%d x %d, metres, . = no edge)\n     ", (int)matrix->vertex_count,
           (int)matrix->vertex_count);
    for (int32_t to = 0; to < matrix->vertex_count; to++) {
        printf("%5d", (int)to);
    }
    printf("\n");
    for (int32_t from = 0; from < matrix->vertex_count; from++) {
        printf("  %2d ", (int)from);
        for (int32_t to = 0; to < matrix->vertex_count; to++) {
            int32_t w = matrix->weights[from * matrix->vertex_count + to];
            if (w == 0) {
                printf("    .");
            } else {
                printf("%5d", (int)w);
            }
        }
        printf("\n");
    }
}

void print_search(const Race *race, int32_t start, bool breadth_first)
{
    const GraphList *graph = &race->circuit.graph;
    SearchResult result;
    if (start < 0 || start >= graph->vertex_count || !search_result_create(&result, graph->vertex_count)) {
        printf("  vertex must be 0..%d\n", (int)graph->vertex_count - 1);
        return;
    }
    bool ok = breadth_first ? graph_bfs_list(graph, start, &result) : graph_dfs_list(graph, start, &result);
    if (ok) {
        printf("\n%s from %d (%s): visited %d of %d vertices\n", breadth_first ? "Breadth-first search (queue)" : "Depth-first search (stack)",
               (int)start, graph->vertices[start].name, (int)result.visited_count, (int)graph->vertex_count);
        for (int32_t i = 0; i < result.visited_count; i++) {
            int32_t v = result.order[i];
            printf("  %2d. %-26s %s %d  (frontier now %d)\n", (int)i + 1, graph->vertices[v].name,
                   breadth_first ? "edges from start:" : "depth:", (int)result.distance[v], (int)result.frontier_log[i]);
        }
        printf("  pit exit reachable from pit entry: %s\n",
               graph_reachable(graph, race->circuit.pit_entry_vertex, race->circuit.pit_exit_vertex) ? "yes" : "NO");
    }
    search_result_destroy(&result);
}

void print_pool(const Race *race)
{
    const FixedPool *pool = &race->event_pool;
    printf("\nEvent pool — static allocation: %d slots in a fixed array inside the Race struct\n", EVENT_POOL_CAPACITY);
    printf("  in use %d, peak %d, first free slot %d\n", (int)pool->used, (int)pool->peak_used, (int)pool->first_free);
    printf("  dynamic allocations (malloc via pitiq_malloc): %" PRId64 " live, %" PRId64 " made in total\n",
           pitiq_live_allocations(), pitiq_total_allocations());
}

void print_log(const Race *race, int32_t from, int32_t to)
{
    for (int32_t i = from; i < to && i < race->log_count; i++) {
        const LogEntry *e = &race->log[i];
        char when[24];
        format_time(e->time_us, when, sizeof when);
        const char *car = e->car_id >= 0 ? race->drivers[e->car_id].code : "";
        const char *other = e->other_id >= 0 ? race->drivers[e->other_id].code : "";
        printf("  [lap %2d %10s] ", (int)e->lap, when);
        switch (e->kind) {
        case LOG_OVERTAKE:    printf("%s passes %s%s\n", car, other, e->value ? " (in the pits)" : ""); break;
        case LOG_PIT:         printf("%s pits for %s tyres\n", car, compound_name((Compound)e->value)); break;
        case LOG_SAFETY_CAR:  printf("SAFETY CAR deployed (planned in at lap %d)\n", (int)e->value); break;
        case LOG_SAFETY_CAR_IN: printf("Safety car in: green flag\n"); break;
        case LOG_VSC:         printf("VIRTUAL SAFETY CAR deployed\n"); break;
        case LOG_VSC_END:     printf("VSC ending: green flag\n"); break;
        case LOG_WEATHER:     printf("Weather now %s\n", weather_name((Weather)e->value)); break;
        case LOG_RETIREMENT:  printf("%s retires on lap %d\n", car, (int)e->value); break;
        case LOG_FASTEST_LAP: printf("Fastest lap: %s on lap %d\n", car, (int)e->value); break;
        case LOG_STRATEGY:    printf("%s strategy updated: next stop lap %d\n", car, (int)e->value); break;
        case LOG_CHEQUERED:   printf("Chequered flag: %s wins\n", car); break;
        case LOG_FINISH:      printf("%s finishes\n", car); break;
        case LOG_START:       printf("Race start: %d laps\n", (int)e->value); break;
        default:              printf("%s\n", log_kind_name(e->kind)); break;
        }
    }
}
