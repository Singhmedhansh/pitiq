/* Tests for graphs (list + matrix), BFS, DFS and both hash tables. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/adt/driver.h"
#include "pitiq/core/memory.h"
#include "pitiq/dsa/graph_list.h"
#include "pitiq/dsa/graph_matrix.h"
#include "pitiq/dsa/graph_search.h"
#include "pitiq/dsa/hash_chaining.h"
#include "pitiq/dsa/hash_open.h"

#include <stdio.h>
#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

/* 0 -> 1 -> 2 -> 3 -> 0 (track loop), 0 -> 4 -> 5 -> 1 (pit lane), 6 isolated */
static void build(GraphList *g)
{
    TEST_ASSERT_TRUE(graph_list_create(g, 8));
    const char *names[] = {"Line", "T1", "T2", "T3", "Pit entry", "Pit exit", "Island"};
    for (int i = 0; i < 7; i++) {
        TEST_ASSERT_EQUAL_INT32(i, graph_list_add_vertex(g, names[i], VERTEX_TRACK, 0, 0));
    }
    graph_list_add_edge(g, 1, 2, 100, EDGE_TRACK);
    graph_list_add_edge(g, 0, 4, 50, EDGE_PIT_LANE);    /* added out of order on purpose */
    graph_list_add_edge(g, 0, 1, 100, EDGE_TRACK);
    graph_list_add_edge(g, 2, 3, 100, EDGE_TRACK);
    graph_list_add_edge(g, 3, 0, 100, EDGE_TRACK);
    graph_list_add_edge(g, 4, 5, 300, EDGE_PIT_LANE);
    graph_list_add_edge(g, 5, 1, 50, EDGE_PIT_LANE);
}

static void test_graph_list_and_matrix_agree(void)
{
    GraphList g;
    GraphMatrix m;
    build(&g);
    TEST_ASSERT_FALSE(graph_list_add_edge(&g, 0, 99, 1, EDGE_TRACK));
    TEST_ASSERT_EQUAL_INT32(7, g.edge_count);
    TEST_ASSERT_EQUAL_INT32(1, g.vertices[0].edges->to);     /* edge list kept sorted */
    TEST_ASSERT_TRUE(graph_matrix_from_list(&m, &g));
    for (int32_t a = 0; a < 7; a++) {
        for (int32_t b = 0; b < 7; b++) {
            TEST_ASSERT_EQUAL(graph_list_has_edge(&g, a, b), graph_matrix_get(&m, a, b) != 0);
        }
    }
    TEST_ASSERT_EQUAL_INT32(300, graph_matrix_get(&m, 4, 5));
    graph_matrix_destroy(&m);
    graph_list_destroy(&g);
}

static void test_bfs_dfs_orders_both_representations(void)
{
    GraphList g;
    GraphMatrix m;
    SearchResult r1, r2;
    build(&g);
    graph_matrix_from_list(&m, &g);
    search_result_create(&r1, 7);
    search_result_create(&r2, 7);

    TEST_ASSERT_TRUE(graph_bfs_list(&g, 0, &r1));
    TEST_ASSERT_TRUE(graph_bfs_matrix(&m, 0, &r2));
    const int32_t bfs[] = {0, 1, 4, 2, 5, 3};
    TEST_ASSERT_EQUAL_INT32(6, r1.visited_count);              /* island not reached */
    TEST_ASSERT_EQUAL_INT32_ARRAY(bfs, r1.order, 6);
    TEST_ASSERT_EQUAL_INT32_ARRAY(bfs, r2.order, 6);
    TEST_ASSERT_EQUAL_INT32(2, r1.distance[5]);
    TEST_ASSERT_EQUAL_INT32(-1, r1.distance[6]);
    TEST_ASSERT_EQUAL_INT32(4, r1.parent[5]);
    TEST_ASSERT_TRUE(r2.counters.node_visits > r1.counters.node_visits); /* matrix scans rows */

    TEST_ASSERT_TRUE(graph_dfs_list(&g, 0, &r1));
    TEST_ASSERT_TRUE(graph_dfs_matrix(&m, 0, &r2));
    const int32_t dfs[] = {0, 1, 2, 3, 4, 5};
    TEST_ASSERT_EQUAL_INT32_ARRAY(dfs, r1.order, 6);
    TEST_ASSERT_EQUAL_INT32_ARRAY(dfs, r2.order, 6);
    TEST_ASSERT_EQUAL_INT32(0, r1.parent[4]);

    TEST_ASSERT_TRUE(graph_reachable(&g, 4, 5));               /* pit entry -> pit exit */
    TEST_ASSERT_TRUE(graph_reachable(&g, 5, 4));               /* round the lap and back in */
    TEST_ASSERT_FALSE(graph_reachable(&g, 0, 6));
    TEST_ASSERT_FALSE(graph_bfs_list(&g, 99, &r1));
    search_result_destroy(&r1);
    search_result_destroy(&r2);
    graph_matrix_destroy(&m);
    graph_list_destroy(&g);
}

static void test_graph_allocation_failures(void)
{
    GraphList g;
    SearchResult r;
    build(&g);
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(graph_list_add_edge(&g, 6, 0, 1, EDGE_TRACK));
    TEST_ASSERT_FALSE(search_result_create(&r, 7));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(7, g.edge_count);
    search_result_create(&r, 7);
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(graph_bfs_list(&g, 0, &r));
    TEST_ASSERT_FALSE(graph_dfs_list(&g, 0, &r));
    pitiq_fail_allocation_after(-1);
    search_result_destroy(&r);
    graph_list_destroy(&g);
}

static Driver pool[600];

static void make_codes(void)
{
    for (int32_t i = 0; i < 600; i++) {
        memset(&pool[i], 0, sizeof pool[i]);
        pool[i].id = i;
        char text[32];
        snprintf(text, sizeof text, "D%04d", (int)(i % 10000));
        memcpy(pool[i].code, text, 6);
    }
}

static uint32_t constant_hash(const char *key)
{
    (void)key;
    return 7u;                                                /* every key collides */
}

static void test_chained_hash_rehash_and_forced_collisions(void)
{
    ChainedHash table;
    make_codes();
    for (int mode = 0; mode < 2; mode++) {
        TEST_ASSERT_TRUE(chained_hash_create(&table, 4));
        if (mode == 1) {
            table.hash = constant_hash;
        }
        for (int32_t i = 0; i < 600; i++) {
            TEST_ASSERT_TRUE(chained_hash_insert(&table, pool[i].code, &pool[i]));
        }
        TEST_ASSERT_EQUAL_INT32(600, table.size);
        TEST_ASSERT_TRUE(table.rehash_count > 0);
        TEST_ASSERT_TRUE(chained_hash_check(&table));
        if (mode == 1) {
            TEST_ASSERT_EQUAL_INT32(600, chained_hash_longest_chain(&table));
        } else {
            TEST_ASSERT_TRUE(chained_hash_longest_chain(&table) < 10);
        }
        for (int32_t i = 0; i < 600; i++) {
            TEST_ASSERT_EQUAL_PTR(&pool[i], chained_hash_find(&table, pool[i].code));
        }
        TEST_ASSERT_NULL(chained_hash_find(&table, "NOPE"));
        TEST_ASSERT_TRUE(chained_hash_insert(&table, pool[3].code, &pool[5]));   /* update */
        TEST_ASSERT_EQUAL_PTR(&pool[5], chained_hash_find(&table, pool[3].code));
        for (int32_t i = 0; i < 600; i += 2) {
            TEST_ASSERT_TRUE(chained_hash_erase(&table, pool[i].code));
        }
        TEST_ASSERT_FALSE(chained_hash_erase(&table, pool[0].code));
        TEST_ASSERT_EQUAL_INT32(300, table.size);
        TEST_ASSERT_NOT_NULL(chained_hash_find(&table, pool[1].code));
        TEST_ASSERT_TRUE(chained_hash_check(&table));
        chained_hash_destroy(&table);
    }
    TEST_ASSERT_TRUE(chained_hash_create(&table, 4));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(chained_hash_insert(&table, "A", &pool[0]));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(0, table.size);
    chained_hash_insert(&table, "A", &pool[0]);
    chained_hash_insert(&table, "B", &pool[1]);
    chained_hash_insert(&table, "C", &pool[2]);
    pitiq_fail_allocation_after(1);                            /* entry ok, rehash fails */
    TEST_ASSERT_TRUE(chained_hash_insert(&table, "D", &pool[3]));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_TRUE(chained_hash_check(&table));
    TEST_ASSERT_EQUAL_PTR(&pool[3], chained_hash_find(&table, "D"));
    chained_hash_destroy(&table);
}

static void test_open_hash_probing_tombstones_and_resize(void)
{
    OpenHash table;
    Team teams[300];
    for (int32_t i = 0; i < 300; i++) {
        memset(&teams[i], 0, sizeof teams[i]);
        char text[32];
        snprintf(text, sizeof text, "T%03d", (int)(i % 1000));
        memcpy(teams[i].code, text, 5);
    }
    for (int mode = 0; mode < 2; mode++) {
        TEST_ASSERT_TRUE(open_hash_create(&table, 4));
        if (mode == 1) {
            table.hash = constant_hash;
        }
        for (int32_t i = 0; i < 300; i++) {
            TEST_ASSERT_TRUE(open_hash_insert(&table, teams[i].code, &teams[i]));
        }
        TEST_ASSERT_TRUE(open_hash_check(&table));
        TEST_ASSERT_TRUE(table.capacity >= 600);
        for (int32_t i = 0; i < 300; i += 3) {
            TEST_ASSERT_TRUE(open_hash_erase(&table, teams[i].code));     /* leaves tombstones */
        }
        TEST_ASSERT_EQUAL_INT32(100, table.tombstones);
        TEST_ASSERT_FALSE(open_hash_erase(&table, teams[0].code));
        for (int32_t i = 0; i < 300; i++) {
            Team *found = open_hash_find(&table, teams[i].code);
            if (i % 3 == 0) {
                TEST_ASSERT_NULL(found);
            } else {
                TEST_ASSERT_EQUAL_PTR(&teams[i], found);   /* found past tombstones */
            }
        }
        TEST_ASSERT_TRUE(open_hash_insert(&table, teams[0].code, &teams[0]));  /* reuses a tombstone */
        TEST_ASSERT_EQUAL_INT32(99, table.tombstones);
        TEST_ASSERT_TRUE(open_hash_check(&table));
        if (mode == 1) {
            TEST_ASSERT_TRUE(table.counters.probes > 10000);   /* clustering is expensive */
        }
        open_hash_destroy(&table);
    }
    TEST_ASSERT_TRUE(open_hash_create(&table, 1));          /* first insert must grow the table */
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(open_hash_insert(&table, "X", &teams[0]));   /* needs to grow, cannot */
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(0, table.size);
    TEST_ASSERT_TRUE(open_hash_check(&table));
    open_hash_destroy(&table);
}

/* Review findings 1, 4, 9, 10, 12: graph input that used to overflow buffers. */
static void test_graph_rejects_bad_edges_and_guards_bounds(void)
{
    GraphList g;
    TEST_ASSERT_TRUE(graph_list_create(&g, 4));
    for (int i = 0; i < 2; i++) {
        graph_list_add_vertex(&g, "v", VERTEX_TRACK, 0, 0);
    }
    TEST_ASSERT_TRUE(graph_list_add_edge(&g, 0, 1, 10, EDGE_TRACK));
    /* Parallel edges used to make out-degree > V and overflow the neighbour buffer. */
    TEST_ASSERT_FALSE(graph_list_add_edge(&g, 0, 1, 20, EDGE_TRACK));
    TEST_ASSERT_FALSE(graph_list_add_edge(&g, 0, 1, 10, EDGE_PIT_LANE));
    TEST_ASSERT_EQUAL_INT32(1, g.edge_count);
    /* A zero-length edge means "no edge" in the matrix; both forms must agree. */
    TEST_ASSERT_FALSE(graph_list_add_edge(&g, 1, 0, 0, EDGE_TRACK));
    TEST_ASSERT_FALSE(graph_list_add_edge(&g, 1, 0, -5, EDGE_TRACK));

    SearchResult r;
    TEST_ASSERT_TRUE(search_result_create(&r, g.vertex_count));
    TEST_ASSERT_TRUE(graph_dfs_list(&g, 0, &r));
    TEST_ASSERT_EQUAL_INT32(2, r.visited_count);
    search_result_destroy(&r);
    /* graph_reachable with an out-of-range target used to read past the result. */
    TEST_ASSERT_TRUE(graph_reachable(&g, 0, 1));
    TEST_ASSERT_FALSE(graph_reachable(&g, 0, 5));
    TEST_ASSERT_FALSE(graph_reachable(&g, 0, -1));
    /* A result array smaller than the graph is refused, not overrun. */
    SearchResult small;
    TEST_ASSERT_TRUE(search_result_create(&small, 1));
    TEST_ASSERT_FALSE(graph_bfs_list(&g, 0, &small));
    TEST_ASSERT_FALSE(graph_dfs_list(&g, 0, &small));
    search_result_destroy(&small);
    graph_list_destroy(&g);
}

/* Review finding 9: the DFS stack is E + 1 items, not V * V. On a 20,000-vertex
   path the old sizing asked for 20,000^2 x 88 bytes (35 GB) and failed. */
static void test_dfs_memory_is_linear_in_edges(void)
{
    enum { N = 20000 };
    GraphList g;
    TEST_ASSERT_TRUE(graph_list_create(&g, N));
    for (int i = 0; i < N; i++) {
        graph_list_add_vertex(&g, "v", VERTEX_TRACK, 0, 0);
    }
    for (int i = 0; i + 1 < N; i++) {
        TEST_ASSERT_TRUE(graph_list_add_edge(&g, i, i + 1, 1, EDGE_TRACK));
    }
    SearchResult r;
    TEST_ASSERT_TRUE(search_result_create(&r, N));
    TEST_ASSERT_TRUE(graph_dfs_list(&g, 0, &r));
    TEST_ASSERT_EQUAL_INT32(N, r.visited_count);
    TEST_ASSERT_EQUAL_INT32(N - 1, r.order[N - 1]);
    search_result_destroy(&r);
    graph_list_destroy(&g);
}

/* Review findings 5, 6, 8: hash tables with no buckets, churn, and long keys. */
static void test_hash_tables_edge_cases(void)
{
    ChainedHash ch;
    OpenHash oh;
    TEST_ASSERT_FALSE(chained_hash_create(&ch, 0));     /* used to "succeed", then divide by zero */
    TEST_ASSERT_FALSE(chained_hash_create(&ch, -3));
    TEST_ASSERT_FALSE(open_hash_create(&oh, 0));
    TEST_ASSERT_FALSE(open_hash_insert(&oh, "VAR", NULL));
    TEST_ASSERT_NULL(open_hash_find(&oh, "VAR"));

    /* Insert/erase churn must not grow the table without bound. */
    TEST_ASSERT_TRUE(open_hash_create(&oh, 8));
    char key[8];
    for (int i = 0; i < 100000; i++) {
        snprintf(key, sizeof key, "K%d", i % 100000);
        TEST_ASSERT_TRUE(open_hash_insert(&oh, key, NULL));
        TEST_ASSERT_TRUE(open_hash_erase(&oh, key));
    }
    TEST_ASSERT_EQUAL_INT32(0, oh.size);
    TEST_ASSERT_TRUE_MESSAGE(oh.capacity <= 16, "open hash grew under churn");
    TEST_ASSERT_TRUE(open_hash_check(&oh));

    /* Keys longer than HASH_KEY_LENGTH - 1 are refused rather than stored truncated. */
    TEST_ASSERT_FALSE(open_hash_insert(&oh, "ABCDEFGHIJ", NULL));
    TEST_ASSERT_TRUE(open_hash_insert(&oh, "ABCDEFG", NULL));
    TEST_ASSERT_NULL(open_hash_find(&oh, "ABCDEFGHIJ"));
    TEST_ASSERT_TRUE(open_hash_check(&oh));
    open_hash_destroy(&oh);
    TEST_ASSERT_FALSE(open_hash_insert(&oh, "VAR", NULL));   /* after destroy */

    TEST_ASSERT_TRUE(chained_hash_create(&ch, 4));
    TEST_ASSERT_FALSE(chained_hash_insert(&ch, "ABCDEFGHIJ", NULL));
    TEST_ASSERT_EQUAL_INT32(0, ch.size);
    TEST_ASSERT_TRUE(chained_hash_check(&ch));
    chained_hash_destroy(&ch);
    TEST_ASSERT_FALSE(chained_hash_insert(&ch, "VAR", NULL));  /* after destroy */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_graph_list_and_matrix_agree);
    RUN_TEST(test_bfs_dfs_orders_both_representations);
    RUN_TEST(test_graph_allocation_failures);
    RUN_TEST(test_chained_hash_rehash_and_forced_collisions);
    RUN_TEST(test_open_hash_probing_tombstones_and_resize);
    RUN_TEST(test_graph_rejects_bad_edges_and_guards_bounds);
    RUN_TEST(test_dfs_memory_is_linear_in_edges);
    RUN_TEST(test_hash_tables_edge_cases);
    return UNITY_END();
}
