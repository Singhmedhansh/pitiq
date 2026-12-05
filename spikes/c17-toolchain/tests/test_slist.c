#include "unity.h"
#include "slist.h"
#include "memory.h"

static SList list;

void setUp(void)    { slist_init(&list); pitiq_fail_allocation_after(-1); }
void tearDown(void) { slist_destroy(&list); TEST_ASSERT_EQUAL_INT(0, pitiq_live_allocations()); }

static void assert_contents(const int32_t *expected, int32_t n)
{
    int32_t buffer[16];
    TEST_ASSERT_EQUAL_INT32(n, list.size);
    TEST_ASSERT_EQUAL_INT32(n, slist_copy_to_array(&list, buffer, 16));
    if (n > 0) TEST_ASSERT_EQUAL_INT32_ARRAY(expected, buffer, n);
    if (n == 0) { TEST_ASSERT_NULL(list.head); TEST_ASSERT_NULL(list.tail); }
    else        { TEST_ASSERT_NULL(list.tail->next); TEST_ASSERT_EQUAL_INT32(expected[n - 1], list.tail->value); }
}

static void test_empty_list(void)          { assert_contents(NULL, 0); TEST_ASSERT_FALSE(slist_contains(&list, 1)); TEST_ASSERT_FALSE(slist_remove_first(&list, 1)); }
static void test_append_keeps_order(void)   { slist_append(&list, 1); slist_append(&list, 2); slist_append(&list, 3); int32_t e[] = {1, 2, 3}; assert_contents(e, 3); }
static void test_remove_head(void)          { slist_append(&list, 1); slist_append(&list, 2); TEST_ASSERT_TRUE(slist_remove_first(&list, 1)); int32_t e[] = {2}; assert_contents(e, 1); }
static void test_remove_tail_updates_tail(void) { slist_append(&list, 1); slist_append(&list, 2); TEST_ASSERT_TRUE(slist_remove_first(&list, 2)); int32_t e[] = {1}; assert_contents(e, 1); slist_append(&list, 9); int32_t f[] = {1, 9}; assert_contents(f, 2); }
static void test_remove_only_node(void)     { slist_append(&list, 5); TEST_ASSERT_TRUE(slist_remove_first(&list, 5)); assert_contents(NULL, 0); }
static void test_remove_missing(void)       { slist_append(&list, 5); TEST_ASSERT_FALSE(slist_remove_first(&list, 6)); int32_t e[] = {5}; assert_contents(e, 1); }
static void test_allocation_failure_leaves_list_unchanged(void)
{
    slist_append(&list, 1);
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(slist_append(&list, 2));
    pitiq_fail_allocation_after(-1);
    int32_t e[] = {1};
    assert_contents(e, 1);
}
static void test_repeated_reset(void)
{
    for (int round = 0; round < 50; round++) {
        for (int32_t v = 0; v < 10; v++) slist_append(&list, v);
        slist_destroy(&list);
        assert_contents(NULL, 0);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_empty_list);
    RUN_TEST(test_append_keeps_order);
    RUN_TEST(test_remove_head);
    RUN_TEST(test_remove_tail_updates_tail);
    RUN_TEST(test_remove_only_node);
    RUN_TEST(test_remove_missing);
    RUN_TEST(test_allocation_failure_leaves_list_unchanged);
    RUN_TEST(test_repeated_reset);
    return UNITY_END();
}
