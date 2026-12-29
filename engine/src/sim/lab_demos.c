#include "pitiq/sim/lab_demos.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/array_stack.h"
#include "pitiq/dsa/avl.h"
#include "pitiq/dsa/bst.h"
#include "pitiq/dsa/circular_queue.h"
#include "pitiq/dsa/clist.h"
#include "pitiq/dsa/dlist.h"
#include "pitiq/dsa/hash_chaining.h"
#include "pitiq/dsa/hash_open.h"
#include "pitiq/dsa/linked_stack.h"
#include "pitiq/dsa/nary_tree.h"
#include "pitiq/dsa/priority_queue.h"
#include "pitiq/dsa/simple_queue.h"
#include "pitiq/dsa/slist.h"
#include "pitiq/dsa/sort.h"
#include "pitiq/strategy/strategy_search.h"

#include <string.h>

#define MAX_DEMO_STEPS 400

typedef struct DemoInfo {
    const char *name;
    const char *title;
} DemoInfo;

static const DemoInfo DEMOS[] = {
    {"slist", "Pit-stop history: append, insert, find and delete"},
    {"dlist", "Standings: an overtake (swap), a retirement (unlink) and an insert"},
    {"clist", "Sectors: a car goes round the ring, then a sector is removed and re-added"},
    {"array_stack", "Undo stack: pushes until overflow, then pops"},
    {"linked_stack", "Redo stack: pushes, then pops until underflow"},
    {"simple_queue", "Outbox queue: the 'false full' problem"},
    {"circular_queue", "Circular queue: indices wrap around the array"},
    {"priority_queue", "Event queue: inserting and extracting real event times"},
    {"heap_sort", "Heap sort of race times"},
    {"nary_tree", "Strategy tree: the search adding its first choices"},
    {"bst", "Lap index BST: insert, search and all three delete cases"},
    {"avl", "Lap index AVL: LL, RR, LR and RL rotations"},
    {"hash_chaining", "Driver lookup: collisions, chains and a rehash"},
    {"hash_open", "Team lookup: linear probing and a tombstone"},
};

#define DEMO_COUNT ((int32_t)(sizeof DEMOS / sizeof DEMOS[0]))

void lab_demo_list(JsonWriter *out)
{
    json_begin_array(out);
    for (int32_t i = 0; i < DEMO_COUNT; i++) {
        json_begin_object(out);
        json_key_string(out, "name", DEMOS[i].name);
        json_key_string(out, "title", DEMOS[i].title);
        json_end_object(out);
    }
    json_end_array(out);
}

/* Real lap times from the race if there are enough, otherwise from the model. */
static int64_t lap_time_from(Race *race, int32_t index)
{
    if (race != NULL && race->lap_bst.size > index) {
        /* walk the BST in pre-order to pick an existing record deterministically */
        BstNode *node = race->lap_bst.root;
        for (int32_t i = 0; i < index && node != NULL; i++) {
            node = (i % 2 == 0 && node->left != NULL) ? node->left : (node->right != NULL ? node->right : node->left);
        }
        if (node != NULL) {
            return node->record.lap_time_us;
        }
    }
    return 81000000 + (int64_t)index * 137000;
}

/* Up to `want` drivers for a demonstration: the race's own cars first, then
   (only when the race has fewer cars) stand-ins with other codes from the
   grid, so every demonstration has enough data even in a two-car race. */
static int32_t demo_drivers(Race *race, Driver **out, int32_t want)
{
    static Driver stand_ins[8];
    static const char *const CODES[] = {"VER", "NOR", "LEC", "RUS", "ALO", "SAI", "GAS", "LAW", "BEA", "HUL", "PER",
                                        "HAD", "PIA", "HAM", "ANT", "STR", "ALB", "COL", "LIN", "CAM", "BOR", "BOT"};
    int32_t count = 0;
    for (int32_t i = 0; i < race->car_count && count < want; i++) {
        out[count++] = &race->drivers[i];
    }
    int32_t used = 0;
    for (int32_t c = 0; c < (int32_t)(sizeof CODES / sizeof CODES[0]) && count < want && used < 8; c++) {
        bool taken = false;
        for (int32_t i = 0; i < race->car_count; i++) {
            taken = taken || strcmp(race->drivers[i].code, CODES[c]) == 0;
        }
        if (!taken) {
            Driver *stand_in = &stand_ins[used];
            memset(stand_in, 0, sizeof *stand_in);
            stand_in->id = race->car_count + used;
            memcpy(stand_in->code, CODES[c], 4);
            stand_in->skill_offset_us = (int64_t)used * 150000;
            out[count++] = stand_in;
            used++;
        }
    }
    return count;
}

static void demo_slist(Race *race, Trace *trace)
{
    SList list;
    slist_init(&list);
    trace_init(trace, slist_snapshot, &list, MAX_DEMO_STEPS);
    list.trace = trace;
    int32_t first_lap = 18;
    if (race != NULL) {
        for (int32_t i = 0; i < race->car_count; i++) {
            if (race->drivers[i].pit_history.head != NULL) {
                first_lap = race->drivers[i].pit_history.head->stop.lap;
                break;
            }
        }
    }
    slist_append(&list, pit_stop_make(first_lap, COMPOUND_MEDIUM, first_lap, COMPOUND_HARD, 2500000, 25000000, NEUTRAL_NONE));
    slist_append(&list, pit_stop_make(first_lap + 17, COMPOUND_HARD, 17, COMPOUND_SOFT, 2700000, 25200000, NEUTRAL_NONE));
    slist_insert_at(&list, 1, pit_stop_make(first_lap + 8, COMPOUND_HARD, 8, COMPOUND_HARD, 2600000, 13000000, NEUTRAL_SC));
    slist_find_lap(&list, first_lap + 17);
    slist_delete_lap(&list, first_lap + 8);
    list.trace = NULL;
    slist_destroy(&list);
}

static void demo_dlist(Race *race, Trace *trace)
{
    DList list;
    dlist_init(&list);
    for (DListNode *node = race->standings.head; node != NULL && list.size < 5; node = node->next) {
        dlist_push_back(&list, node->driver);   /* the current top five, in order */
    }
    Driver *extra[MAX_CARS + 5];
    int32_t extra_count = demo_drivers(race, extra, 5 + race->car_count);
    for (int32_t i = 0; i < extra_count && list.size < 5; i++) {
        if (dlist_find_code(&list, extra[i]->code) == NULL) {
            dlist_push_back(&list, extra[i]);   /* fewer than five cars running: fill up */
        }
    }
    counters_reset(&list.counters);
    trace_init(trace, dlist_snapshot, &list, MAX_DEMO_STEPS);
    list.trace = trace;
    Driver *last_driver = list.tail->driver;
    dlist_swap_adjacent(&list, list.head->next, list.head->next->next);   /* P3 passes P2 */
    dlist_unlink(&list, list.tail);                                        /* the last car retires */
    dlist_insert_after(&list, list.head, last_driver);                     /* (re)insert after P1 */
    list.trace = NULL;
    dlist_destroy(&list);
}

static void demo_clist(Race *race, Trace *trace)
{
    CList list;
    clist_init(&list);
    const CListNode *source = clist_first(&race->circuit.sectors);
    for (int32_t i = 0; i < race->circuit.sectors.size; i++) {
        clist_append(&list, source->sector);
        source = source->next;
    }
    trace_init(trace, clist_snapshot, &list, MAX_DEMO_STEPS);
    list.trace = trace;
    CListNode *car = clist_first(&list);
    for (int32_t step = 0; step < 4; step++) {
        car = clist_advance(&list, car);        /* S1 -> S2 -> S3 -> S1 -> S2 */
    }
    Sector removed = clist_first(&list)->next->sector;
    clist_delete_index(&list, removed.index);
    clist_append(&list, removed);
    list.trace = NULL;
    clist_destroy(&list);
}

static StackItem plan_item(int32_t pit_lap)
{
    StackItem item = stack_item_value(pit_lap);
    strategy_plan_add_stint(&item.plan, COMPOUND_MEDIUM, pit_lap);
    strategy_plan_add_stint(&item.plan, COMPOUND_HARD, 53);
    return item;
}

static void demo_array_stack(Race *race, Trace *trace)
{
    (void)race;
    ArrayStack stack;
    StackItem out;
    array_stack_create(&stack, 4);
    trace_init(trace, array_stack_snapshot, &stack, MAX_DEMO_STEPS);
    stack.trace = trace;
    for (int32_t i = 0; i < 5; i++) {
        array_stack_push(&stack, plan_item(18 + 2 * i));   /* the fifth push overflows */
    }
    array_stack_pop(&stack, &out);
    array_stack_pop(&stack, &out);
    stack.trace = NULL;
    array_stack_destroy(&stack);
}

static void demo_linked_stack(Race *race, Trace *trace)
{
    (void)race;
    LinkedStack stack;
    StackItem out;
    linked_stack_init(&stack);
    trace_init(trace, linked_stack_snapshot, &stack, MAX_DEMO_STEPS);
    stack.trace = trace;
    for (int32_t i = 0; i < 3; i++) {
        linked_stack_push(&stack, plan_item(20 + 3 * i));
    }
    for (int32_t i = 0; i < 4; i++) {
        linked_stack_pop(&stack, &out);                   /* the fourth pop finds it empty */
    }
    stack.trace = NULL;
    linked_stack_destroy(&stack);
}

static void demo_simple_queue(Race *race, Trace *trace)
{
    SimpleQueue queue;
    QueueItem out;
    simple_queue_create(&queue, 5);
    trace_init(trace, simple_queue_snapshot, &queue, MAX_DEMO_STEPS);
    queue.trace = trace;
    for (int32_t i = 0; i < 5; i++) {
        simple_queue_enqueue(&queue, queue_item_value(i, race->clock_us + i * 1000));
    }
    simple_queue_dequeue(&queue, &out);
    simple_queue_dequeue(&queue, &out);
    simple_queue_enqueue(&queue, queue_item_value(5, 0));   /* refused: false full */
    for (int32_t i = 0; i < 3; i++) {
        simple_queue_dequeue(&queue, &out);
    }
    simple_queue_enqueue(&queue, queue_item_value(6, 0));   /* empty again: indices reset */
    queue.trace = NULL;
    simple_queue_destroy(&queue);
}

static void demo_circular_queue(Race *race, Trace *trace)
{
    CircularQueue queue;
    QueueItem out;
    circular_queue_create(&queue, 5, CQ_REJECT_WHEN_FULL);
    trace_init(trace, circular_queue_snapshot, &queue, MAX_DEMO_STEPS);
    queue.trace = trace;
    const CircularQueue *telemetry = &race->drivers[0].telemetry;
    for (int32_t i = 0; i < 5; i++) {
        QueueItem item = queue_item_value(i % 3, 30000000 + i * 250000);
        circular_queue_get(telemetry, i, &item);           /* real sector times when available */
        circular_queue_enqueue(&queue, item);
    }
    circular_queue_dequeue(&queue, &out);
    circular_queue_dequeue(&queue, &out);
    circular_queue_enqueue(&queue, queue_item_value(1, 34000000));   /* wraps to slot 0 */
    circular_queue_enqueue(&queue, queue_item_value(2, 33000000));   /* slot 1 */
    circular_queue_enqueue(&queue, queue_item_value(0, 25000000));   /* full: refused */
    queue.trace = NULL;
    circular_queue_destroy(&queue);
}

static void demo_priority_queue(Race *race, Trace *trace)
{
    PriorityQueue queue;
    HeapItem out;
    priority_queue_create(&queue, 8);
    trace_init(trace, binary_heap_snapshot, &queue.heap, MAX_DEMO_STEPS);
    queue.heap.trace = trace;
    int32_t inserted = 0;
    for (int32_t i = 0; i < race->events.heap.size && inserted < 7; i++) {
        const HeapItem *real = &race->events.heap.items[race->events.heap.size - 1 - i];
        priority_queue_push(&queue, real->primary, real->secondary, real->tertiary, real->payload);
        inserted++;
    }
    for (int32_t i = inserted; i < 7; i++) {
        priority_queue_push(&queue, race->clock_us + (7 - i) * 900000, EVENT_SECTOR_END, i % race->car_count, i);
    }
    priority_queue_pop(&queue, &out);
    priority_queue_pop(&queue, &out);
    queue.heap.trace = NULL;
    priority_queue_destroy(&queue);
}

typedef struct SortView {
    SortItem *items;
    int32_t   count;
    Driver  **drivers;
} SortView;

static void sort_snapshot(const void *structure, JsonWriter *out)
{
    const SortView *view = structure;
    json_begin_object(out);
    json_key_string(out, "kind", "heap_sort");
    json_key(out, "items");
    json_begin_array(out);
    for (int32_t i = 0; i < view->count; i++) {
        json_begin_object(out);
        json_key_int(out, "index", i);
        json_key_int(out, "key", view->items[i].key);
        json_key_string(out, "code", view->drivers[view->items[i].id]->code);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

static void demo_heap_sort(Race *race, Trace *trace)
{
    SortItem items[8];
    Driver *drivers[8];
    int32_t count = demo_drivers(race, drivers, 8);
    for (int32_t i = 0; i < count; i++) {
        const Driver *driver = drivers[i];
        items[i].key = driver->best_lap_us > 0 ? driver->best_lap_us : race->model.base_lap_us + driver->skill_offset_us;
        items[i].id = i;
    }
    SortView view = {items, count, drivers};
    trace_init(trace, sort_snapshot, &view, MAX_DEMO_STEPS);
    heap_sort(items, count, NULL, trace);
}

static void demo_nary_tree(Race *race, Trace *trace)
{
    StrategySearch search;
    StrategyInput input = race_strategy_input(race, &race->drivers[0]);
    /* The search from "now" has nothing to decide late in the race or after
       the flag, so the demonstration always plans car 1 from the start. */
    input.laps_done = 0;
    input.choose_start_compound = false;
    input.current_compound = COMPOUND_MEDIUM;
    input.current_age = 0;
    input.compounds_used_mask = 0;
    input.weather = WEATHER_DRY;
    input.pit_loss_discounted_us = input.pit_loss_us;
    input.discount_until_lap = -1;
    input.display_max_nodes = 25;
    input.max_stops = 2;
    /* Three pit laps per tyre (laps 14, 28 and 42 of 53), so each node has a
       handful of children and the drawing shows the tree going a level deeper. */
    int32_t step = (input.model.race_laps + 3) / 4;
    input.lap_step = input.model.race_laps < 20 || step < 1 ? 1 : step;
    if (!strategy_search_begin(&search, &input)) {
        return;
    }
    trace_init(trace, nary_tree_snapshot, &search.tree, MAX_DEMO_STEPS);
    search.tree.trace = trace;
    strategy_search_step(&search, 4);       /* the first four expansions */
    search.tree.trace = NULL;
    strategy_search_end(&search);
}

static LapRecord record_at(const Race *race, int64_t time_us, int32_t lap)
{
    LapRecord record;
    record.lap_time_us = time_us;
    record.driver_id = lap % race->car_count;
    record.lap = lap;
    return record;
}

static void demo_bst(Race *race, Trace *trace)
{
    Bst tree;
    bst_init(&tree);
    trace_init(trace, bst_snapshot, &tree, MAX_DEMO_STEPS);
    tree.trace = trace;
    int64_t base = lap_time_from(race, 0);
    const int64_t offsets[] = {0, -400000, 500000, -700000, -200000, 300000, 800000};
    for (int32_t i = 0; i < 7; i++) {
        bst_insert(&tree, record_at(race, base + offsets[i], i + 1));
    }
    LapRecord key = record_at(race, base - 200000, 5);
    bst_search(&tree, &key);
    key = record_at(race, base + 800000, 7);       /* leaf */
    bst_delete(&tree, &key);
    key = record_at(race, base + 500000, 3);       /* one child */
    bst_delete(&tree, &key);
    key = record_at(race, base, 1);                /* two children: the root */
    bst_delete(&tree, &key);
    tree.trace = NULL;
    bst_destroy(&tree);
}

static void demo_avl(Race *race, Trace *trace)
{
    Avl tree;
    avl_init(&tree);
    trace_init(trace, avl_snapshot, &tree, MAX_DEMO_STEPS);
    tree.trace = trace;
    int64_t base = lap_time_from(race, 1);
    /* 30,20,10 -> LL;  40,50 -> RR;  15? then 17 -> LR/RL as the tree requires */
    const int64_t steps[] = {30, 20, 10, 40, 50, 25, 27, 5, 7};
    for (int32_t i = 0; i < 9; i++) {
        avl_insert(&tree, record_at(race, base + steps[i] * 100000, i + 1));
    }
    tree.trace = NULL;
    avl_destroy(&tree);
}

static void demo_hash_chaining(Race *race, Trace *trace)
{
    ChainedHash table;
    Driver *drivers[6];
    int32_t count = demo_drivers(race, drivers, 6);
    chained_hash_create(&table, 4);
    trace_init(trace, chained_hash_snapshot, &table, MAX_DEMO_STEPS);
    table.trace = trace;
    for (int32_t i = 0; i < count; i++) {
        chained_hash_insert(&table, drivers[i]->code, drivers[i]);   /* 4th insert triggers a rehash */
    }
    chained_hash_find(&table, drivers[count - 1]->code);
    chained_hash_find(&table, "ZZZ");
    table.trace = NULL;
    chained_hash_destroy(&table);
}

static void demo_hash_open(Race *race, Trace *trace)
{
    OpenHash table;
    open_hash_create(&table, 16);
    trace_init(trace, open_hash_snapshot, &table, MAX_DEMO_STEPS);
    table.trace = trace;
    for (int32_t t = 0; t < 6; t++) {
        open_hash_insert(&table, race->teams[t].code, &race->teams[t]);
    }
    open_hash_erase(&table, race->teams[2].code);            /* leaves a tombstone */
    open_hash_find(&table, race->teams[5].code);
    open_hash_insert(&table, race->teams[2].code, &race->teams[2]);
    table.trace = NULL;
    open_hash_destroy(&table);
}

bool lab_demo_run(const char *scenario, Race *race, JsonWriter *out)
{
    typedef void (*DemoFunction)(Race *race, Trace *trace);
    static const DemoFunction FUNCTIONS[] = {
        demo_slist, demo_dlist, demo_clist, demo_array_stack, demo_linked_stack, demo_simple_queue,
        demo_circular_queue, demo_priority_queue, demo_heap_sort, demo_nary_tree, demo_bst, demo_avl,
        demo_hash_chaining, demo_hash_open,
    };
    if (race == NULL) {
        return false;
    }
    for (int32_t i = 0; i < DEMO_COUNT; i++) {
        if (strcmp(DEMOS[i].name, scenario) == 0) {
            Trace trace;
            trace_init(&trace, NULL, NULL, MAX_DEMO_STEPS);
            FUNCTIONS[i](race, &trace);
            json_begin_object(out);
            json_key_string(out, "scenario", DEMOS[i].name);
            json_key_string(out, "title", DEMOS[i].title);
            json_key_string(out, "source", "demonstration");
            json_key(out, "trace");
            trace_to_json(&trace, out);
            json_end_object(out);
            trace_destroy(&trace);
            return true;
        }
    }
    return false;
}
