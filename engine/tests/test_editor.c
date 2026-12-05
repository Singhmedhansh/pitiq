/* Undo/redo tests for the strategy editor (array stack + linked stack). */
#include "unity.h"
#include "test_support.h"

#include "pitiq/core/memory.h"
#include "pitiq/strategy/strategy_editor.h"

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static StrategyPlan plan_with_stop(int32_t lap)
{
    StrategyPlan plan = strategy_plan_empty(0, 0);
    strategy_plan_add_stint(&plan, COMPOUND_MEDIUM, lap);
    strategy_plan_add_stint(&plan, COMPOUND_HARD, 53);
    return plan;
}

static void test_undo_redo_sequence(void)
{
    StrategyEditor editor;
    TEST_ASSERT_TRUE(strategy_editor_create(&editor, plan_with_stop(20)));
    TEST_ASSERT_FALSE(strategy_editor_undo(&editor));          /* nothing to undo yet */
    TEST_ASSERT_FALSE(strategy_editor_redo(&editor));
    strategy_editor_apply(&editor, plan_with_stop(22));
    strategy_editor_apply(&editor, plan_with_stop(24));
    TEST_ASSERT_TRUE(strategy_editor_undo(&editor));
    TEST_ASSERT_EQUAL_INT32(22, editor.current.stints[0].end_lap);
    TEST_ASSERT_TRUE(strategy_editor_undo(&editor));
    TEST_ASSERT_EQUAL_INT32(20, editor.current.stints[0].end_lap);
    TEST_ASSERT_FALSE(strategy_editor_undo(&editor));          /* past the start: no-op */
    TEST_ASSERT_EQUAL_INT32(20, editor.current.stints[0].end_lap);
    TEST_ASSERT_TRUE(strategy_editor_redo(&editor));
    TEST_ASSERT_EQUAL_INT32(22, editor.current.stints[0].end_lap);
    strategy_editor_apply(&editor, plan_with_stop(30));         /* new edit clears redo */
    TEST_ASSERT_FALSE(strategy_editor_redo(&editor));
    TEST_ASSERT_TRUE(strategy_editor_undo(&editor));
    TEST_ASSERT_EQUAL_INT32(22, editor.current.stints[0].end_lap);
    strategy_editor_destroy(&editor);
}

static void test_undo_capacity_drops_oldest(void)
{
    StrategyEditor editor;
    TEST_ASSERT_TRUE(strategy_editor_create(&editor, plan_with_stop(10)));
    for (int32_t i = 0; i < UNDO_CAPACITY + 5; i++) {
        TEST_ASSERT_TRUE(strategy_editor_apply(&editor, plan_with_stop(11 + i % 30)));
    }
    TEST_ASSERT_EQUAL_INT32(5, editor.dropped);
    int32_t undos = 0;
    while (strategy_editor_undo(&editor)) {
        undos++;
    }
    TEST_ASSERT_EQUAL_INT32(UNDO_CAPACITY, undos);
    strategy_editor_destroy(&editor);
}

static void test_undo_with_allocation_failure_changes_nothing(void)
{
    StrategyEditor editor;
    TEST_ASSERT_TRUE(strategy_editor_create(&editor, plan_with_stop(10)));
    strategy_editor_apply(&editor, plan_with_stop(12));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(strategy_editor_undo(&editor));          /* redo push cannot allocate */
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(12, editor.current.stints[0].end_lap);
    TEST_ASSERT_TRUE(strategy_editor_undo(&editor));
    TEST_ASSERT_EQUAL_INT32(10, editor.current.stints[0].end_lap);
    strategy_editor_destroy(&editor);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_undo_redo_sequence);
    RUN_TEST(test_undo_capacity_drops_oldest);
    RUN_TEST(test_undo_with_allocation_failure_changes_nothing);
    return UNITY_END();
}
