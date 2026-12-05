/* Tests for the singly, doubly and circular linked lists. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/adt/driver.h"
#include "pitiq/core/memory.h"
#include "pitiq/dsa/clist.h"
#include "pitiq/core/trace.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/dsa/dlist.h"
#include "pitiq/dsa/slist.h"

#include <stdio.h>
#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

/* ---------- singly linked list ---------- */

static void assert_laps(const SList *list, const int32_t *laps, int32_t n)
{
    PitStop buffer[64];
    TEST_ASSERT_TRUE(slist_check(list));
    TEST_ASSERT_EQUAL_INT32(n, slist_to_array(list, buffer, 64));
    for (int32_t i = 0; i < n; i++) {
        TEST_ASSERT_EQUAL_INT32(laps[i], buffer[i].lap);
    }
}

static void test_slist_empty_and_invalid(void)
{
    SList list;
    slist_init(&list);
    assert_laps(&list, NULL, 0);
    TEST_ASSERT_NULL(slist_find_lap(&list, 3));
    TEST_ASSERT_FALSE(slist_delete_lap(&list, 3));
    TEST_ASSERT_FALSE(slist_insert_at(&list, 1, test_stop(1)));
    TEST_ASSERT_FALSE(slist_insert_at(&list, -1, test_stop(1)));
    slist_destroy(&list);
}

static void test_slist_insert_positions_and_delete_cases(void)
{
    SList list;
    slist_init(&list);
    slist_append(&list, test_stop(20));
    slist_append(&list, test_stop(40));
    slist_insert_at(&list, 0, test_stop(10));      /* head */
    slist_insert_at(&list, 2, test_stop(30));      /* middle */
    slist_insert_at(&list, 4, test_stop(50));      /* tail */
    int32_t all[] = {10, 20, 30, 40, 50};
    assert_laps(&list, all, 5);
    TEST_ASSERT_EQUAL_INT32(30, slist_find_lap(&list, 30)->stop.lap);
    TEST_ASSERT_TRUE(slist_delete_lap(&list, 10));  /* head */
    TEST_ASSERT_TRUE(slist_delete_lap(&list, 50));  /* tail: tail pointer must move */
    TEST_ASSERT_TRUE(slist_delete_lap(&list, 30));  /* middle */
    int32_t left[] = {20, 40};
    assert_laps(&list, left, 2);
    slist_append(&list, test_stop(60));
    int32_t after[] = {20, 40, 60};
    assert_laps(&list, after, 3);
    TEST_ASSERT_TRUE(slist_delete_lap(&list, 20));
    TEST_ASSERT_TRUE(slist_delete_lap(&list, 40));
    TEST_ASSERT_TRUE(slist_delete_lap(&list, 60));  /* only node */
    assert_laps(&list, NULL, 0);
    slist_destroy(&list);
}

static void test_slist_allocation_failure_leaves_list_unchanged(void)
{
    SList list;
    slist_init(&list);
    slist_append(&list, test_stop(1));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(slist_append(&list, test_stop(2)));
    TEST_ASSERT_FALSE(slist_insert_at(&list, 0, test_stop(3)));
    pitiq_fail_allocation_after(-1);
    int32_t one[] = {1};
    assert_laps(&list, one, 1);
    slist_destroy(&list);
}

static void test_slist_counters_and_trace(void)
{
    SList list;
    Trace trace;
    slist_init(&list);
    trace_init(&trace, slist_snapshot, &list, 100);
    list.trace = &trace;
    slist_append(&list, test_stop(5));
    slist_append(&list, test_stop(9));
    TEST_ASSERT_EQUAL_INT64(2, list.counters.allocations);
    TEST_ASSERT_EQUAL_INT64(4, list.counters.pointer_writes);  /* head+tail, then next+tail */
    TEST_ASSERT_TRUE(trace.count >= 6);
    TEST_ASSERT_NOT_NULL(strstr(trace.steps[trace.count - 1].state_json, "\"size\":2"));
    trace_destroy(&trace);
    slist_destroy(&list);
}

static void test_slist_repeated_reset(void)
{
    SList list;
    slist_init(&list);
    for (int round = 0; round < 1000; round++) {
        for (int32_t lap = 0; lap < 5; lap++) {
            slist_append(&list, test_stop(lap));
        }
        slist_destroy(&list);
        TEST_ASSERT_TRUE(slist_check(&list));
    }
}

/* ---------- doubly linked list ---------- */

static Driver drivers[8];

static void make_drivers(void)
{
    const char *codes[] = {"AAA", "BBB", "CCC", "DDD", "EEE", "FFF", "GGG", "HHH"};
    for (int32_t i = 0; i < 8; i++) {
        memset(&drivers[i], 0, sizeof drivers[i]);
        drivers[i].id = i;
        strcpy(drivers[i].code, codes[i]);
    }
}

static void assert_order(const DList *list, const char *expected)
{
    char actual[64] = "";
    TEST_ASSERT_TRUE_MESSAGE(dlist_check(list), "prev/next pointers disagree");
    for (const DListNode *node = list->head; node != NULL; node = node->next) {
        strncat(actual, node->driver->code, 3);
    }
    TEST_ASSERT_EQUAL_STRING(expected, actual);
}

static void test_dlist_insert_unlink_find(void)
{
    DList list;
    make_drivers();
    dlist_init(&list);
    assert_order(&list, "");
    DListNode *a = dlist_push_back(&list, &drivers[0]);
    DListNode *c = dlist_push_back(&list, &drivers[2]);
    dlist_insert_after(&list, a, &drivers[1]);
    dlist_insert_after(&list, NULL, &drivers[3]);      /* at head */
    assert_order(&list, "DDDAAABBBCCC");
    TEST_ASSERT_EQUAL_PTR(c, dlist_find_code(&list, "CCC"));
    TEST_ASSERT_NULL(dlist_find_code(&list, "ZZZ"));
    TEST_ASSERT_EQUAL_INT32(4, dlist_position_of(&list, c));
    dlist_unlink(&list, list.head);                     /* head */
    dlist_unlink(&list, c);                             /* tail */
    assert_order(&list, "AAABBB");
    dlist_unlink(&list, list.head->next);               /* middle-ish */
    dlist_unlink(&list, list.head);                     /* only node */
    assert_order(&list, "");
    TEST_ASSERT_NULL(list.tail);
    dlist_destroy(&list);
}

static void test_dlist_swap_adjacent_every_position(void)
{
    DList list;
    make_drivers();
    dlist_init(&list);
    for (int i = 0; i < 4; i++) {
        dlist_push_back(&list, &drivers[i]);
    }
    dlist_swap_adjacent(&list, list.head, list.head->next);           /* at head */
    assert_order(&list, "BBBAAACCCDDD");
    dlist_swap_adjacent(&list, list.tail->prev, list.tail);           /* at tail */
    assert_order(&list, "BBBAAADDDCCC");
    dlist_swap_adjacent(&list, list.head->next, list.head->next->next); /* middle */
    assert_order(&list, "BBBDDDAAACCC");
    dlist_destroy(&list);

    dlist_init(&list);
    dlist_push_back(&list, &drivers[0]);
    dlist_push_back(&list, &drivers[1]);
    dlist_swap_adjacent(&list, list.head, list.tail);                 /* two-node list */
    assert_order(&list, "BBBAAA");
    TEST_ASSERT_EQUAL_PTR(list.tail, list.head->next);
    TEST_ASSERT_EQUAL_INT64(6, list.counters.pointer_writes - 8);    /* 2 inserts x 4 writes, then the swap writes 6 */
    dlist_destroy(&list);
}

/* Snapshots taken in the middle of a swap must still show every node once. */
static void test_dlist_trace_snapshots_complete_mid_swap(void)
{
    DList list;
    Trace trace;
    make_drivers();
    dlist_init(&list);
    for (int i = 0; i < 4; i++) {
        dlist_push_back(&list, &drivers[i]);
    }
    trace_init(&trace, dlist_snapshot, &list, 50);
    list.trace = &trace;
    dlist_swap_adjacent(&list, list.head->next, list.head->next->next);
    TEST_ASSERT_EQUAL_INT32(4, trace.count);
    for (int32_t s = 0; s < trace.count; s++) {
        const char *json = trace.steps[s].state_json;
        TEST_ASSERT_NOT_NULL(json);
        const char *codes[] = {"AAA", "BBB", "CCC", "DDD"};
        for (int c = 0; c < 4; c++) {
            const char *first = strstr(json, codes[c]);
            TEST_ASSERT_NOT_NULL_MESSAGE(first, "a node is missing from a mid-swap snapshot");
            TEST_ASSERT_NULL_MESSAGE(strstr(first + 3, codes[c]), "a node appears twice");
        }
    }
    list.trace = NULL;
    trace_destroy(&trace);
    dlist_destroy(&list);
}

static void test_dlist_random_swaps_match_array_reference(void)
{
    DList list;
    int32_t reference[8];
    uint32_t seed = 7;
    make_drivers();
    dlist_init(&list);
    for (int32_t i = 0; i < 8; i++) {
        dlist_push_back(&list, &drivers[i]);
        reference[i] = i;
    }
    for (int step = 0; step < 5000; step++) {
        int32_t k = (int32_t)(test_random(&seed) % 7);       /* swap positions k and k+1 */
        DListNode *front = list.head;
        for (int32_t i = 0; i < k; i++) {
            front = front->next;
        }
        dlist_swap_adjacent(&list, front, front->next);
        int32_t t = reference[k];
        reference[k] = reference[k + 1];
        reference[k + 1] = t;
        TEST_ASSERT_TRUE(dlist_check(&list));
    }
    int32_t i = 0;
    for (const DListNode *node = list.head; node != NULL; node = node->next) {
        TEST_ASSERT_EQUAL_INT32(reference[i], node->driver->id);
        i++;
    }
    dlist_destroy(&list);
}

static void test_dlist_allocation_failure(void)
{
    DList list;
    make_drivers();
    dlist_init(&list);
    dlist_push_back(&list, &drivers[0]);
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_NULL(dlist_push_back(&list, &drivers[1]));
    TEST_ASSERT_NULL(dlist_insert_after(&list, NULL, &drivers[1]));
    pitiq_fail_allocation_after(-1);
    assert_order(&list, "AAA");
    dlist_destroy(&list);
}

/* ---------- circular linked list ---------- */

static Sector sector(int32_t index)
{
    Sector s;
    memset(&s, 0, sizeof s);
    s.index = index;
    s.name[0] = 'S';
    s.name[1] = (char)('1' + index);
    s.name[2] = '\0';
    s.share_ppm = 333333;
    return s;
}

static void test_clist_ring_properties(void)
{
    CList list;
    clist_init(&list);
    TEST_ASSERT_TRUE(clist_check(&list));
    TEST_ASSERT_NULL(clist_first(&list));
    TEST_ASSERT_FALSE(clist_delete_index(&list, 0));
    clist_append(&list, sector(0));
    TEST_ASSERT_EQUAL_PTR(list.last, list.last->next);      /* one node points to itself */
    TEST_ASSERT_EQUAL_PTR(list.last, clist_advance(&list, list.last));
    clist_append(&list, sector(1));
    clist_append(&list, sector(2));
    TEST_ASSERT_TRUE(clist_check(&list));
    CListNode *node = clist_first(&list);
    for (int lap = 0; lap < 3; lap++) {                     /* wraps every 3 steps */
        for (int32_t s = 0; s < 3; s++) {
            TEST_ASSERT_EQUAL_INT32(s, node->sector.index);
            node = clist_advance(&list, node);
        }
    }
    TEST_ASSERT_EQUAL_INT32(2, clist_find_index(&list, 2)->sector.index);
    TEST_ASSERT_NULL(clist_find_index(&list, 9));
    TEST_ASSERT_TRUE(clist_delete_index(&list, 2));          /* last node */
    TEST_ASSERT_EQUAL_INT32(1, list.last->sector.index);
    TEST_ASSERT_TRUE(clist_delete_index(&list, 0));          /* first node */
    TEST_ASSERT_TRUE(clist_check(&list));
    TEST_ASSERT_FALSE(clist_delete_index(&list, 7));
    TEST_ASSERT_TRUE(clist_delete_index(&list, 1));          /* only node */
    TEST_ASSERT_NULL(list.last);
    TEST_ASSERT_TRUE(clist_check(&list));
    clist_destroy(&list);
}

static void test_clist_allocation_failure_and_reset(void)
{
    CList list;
    clist_init(&list);
    clist_append(&list, sector(0));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(clist_append(&list, sector(1)));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(1, list.size);
    TEST_ASSERT_TRUE(clist_check(&list));
    for (int round = 0; round < 1000; round++) {
        clist_destroy(&list);
        clist_append(&list, sector(0));
        clist_append(&list, sector(1));
    }
    clist_destroy(&list);
}

/* Review finding 7: the delete snapshot showed a node twice (size not yet
   decremented) and crashed when deleting the only node. */
/* Review finding 16: clist_check passed a 1-node ring claiming size 3. */
static void test_clist_check_detects_wrong_size(void)
{
    CList list;
    clist_init(&list);
    TEST_ASSERT_TRUE(clist_append(&list, sector(0)));
    TEST_ASSERT_TRUE(clist_check(&list));
    list.size = 3;                               /* corrupt the count */
    TEST_ASSERT_FALSE(clist_check(&list));
    list.size = 1;
    clist_destroy(&list);
}

static void test_clist_delete_snapshot_matches_ring(void)
{
    CList list;
    clist_init(&list);
    Trace trace;
    trace_init(&trace, clist_snapshot, &list, 50);
    for (int i = 0; i < 4; i++) {
        clist_append(&list, sector(i));
    }
    list.trace = &trace;
    TEST_ASSERT_TRUE(clist_delete_index(&list, 1));
    const char *last = trace.steps[trace.count - 1].state_json;
    TEST_ASSERT_NOT_NULL(strstr(last, "\"size\":3"));
    /* S1 (index 0) must appear exactly once in the snapshot of 3 nodes. */
    int s0 = 0;
    for (const char *p = last; (p = strstr(p, "\"index\":0")) != NULL; p++) {
        s0++;
    }
    TEST_ASSERT_EQUAL_INT(1, s0);
    list.trace = NULL;
    clist_destroy(&list);
    clist_init(&list);
    clist_append(&list, sector(7));
    trace_clear(&trace);
    list.trace = &trace;
    TEST_ASSERT_TRUE(clist_delete_index(&list, 7));          /* only node: used to crash */
    TEST_ASSERT_EQUAL_INT32(0, list.size);
    trace_destroy(&trace);
    clist_destroy(&list);
}

/* Review finding 14: snapshots of long lists say they are truncated. */
static void test_dlist_snapshot_reports_truncation(void)
{
    static Driver many[70];
    DList list;
    dlist_init(&list);
    for (int i = 0; i < 70; i++) {
        many[i].id = i;
        TEST_ASSERT_NOT_NULL(dlist_push_back(&list, &many[i]));
    }
    JsonWriter w;
    TEST_ASSERT_TRUE(json_init(&w));
    dlist_to_json(&list, &w);
    TEST_ASSERT_NOT_NULL(strstr(w.text, "\"truncated\":true"));
    json_destroy(&w);
    dlist_destroy(&list);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_slist_empty_and_invalid);
    RUN_TEST(test_slist_insert_positions_and_delete_cases);
    RUN_TEST(test_slist_allocation_failure_leaves_list_unchanged);
    RUN_TEST(test_slist_counters_and_trace);
    RUN_TEST(test_slist_repeated_reset);
    RUN_TEST(test_dlist_insert_unlink_find);
    RUN_TEST(test_dlist_swap_adjacent_every_position);
    RUN_TEST(test_dlist_trace_snapshots_complete_mid_swap);
    RUN_TEST(test_dlist_random_swaps_match_array_reference);
    RUN_TEST(test_dlist_allocation_failure);
    RUN_TEST(test_clist_ring_properties);
    RUN_TEST(test_clist_allocation_failure_and_reset);
    RUN_TEST(test_clist_delete_snapshot_matches_ring);
    RUN_TEST(test_dlist_snapshot_reports_truncation);
    RUN_TEST(test_clist_check_detects_wrong_size);
    return UNITY_END();
}
