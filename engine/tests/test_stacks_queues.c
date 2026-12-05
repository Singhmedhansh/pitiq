/* Tests for array stack, linked stack, simple queue and circular queue. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/array_stack.h"
#include "pitiq/dsa/circular_queue.h"
#include "pitiq/dsa/linked_stack.h"
#include "pitiq/dsa/simple_queue.h"

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static void test_array_stack_lifo_overflow_underflow(void)
{
    ArrayStack stack;
    StackItem out;
    TEST_ASSERT_FALSE(array_stack_create(&stack, 0));
    TEST_ASSERT_TRUE(array_stack_create(&stack, 3));
    TEST_ASSERT_TRUE(array_stack_is_empty(&stack));
    TEST_ASSERT_FALSE(array_stack_pop(&stack, &out));       /* underflow */
    TEST_ASSERT_FALSE(array_stack_peek(&stack, &out));
    for (int32_t i = 1; i <= 3; i++) {
        TEST_ASSERT_TRUE(array_stack_push(&stack, stack_item_value(i)));
    }
    TEST_ASSERT_TRUE(array_stack_is_full(&stack));
    TEST_ASSERT_FALSE(array_stack_push(&stack, stack_item_value(4)));  /* overflow */
    TEST_ASSERT_EQUAL_INT32(3, array_stack_size(&stack));
    TEST_ASSERT_TRUE(array_stack_peek(&stack, &out));
    TEST_ASSERT_EQUAL_INT32(3, out.value);
    for (int32_t i = 3; i >= 1; i--) {
        TEST_ASSERT_TRUE(array_stack_pop(&stack, &out));
        TEST_ASSERT_EQUAL_INT32(i, out.value);
    }
    TEST_ASSERT_TRUE(array_stack_is_empty(&stack));
    TEST_ASSERT_EQUAL_INT32(3, stack.peak_size);
    array_stack_destroy(&stack);
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(array_stack_create(&stack, 4));
    pitiq_fail_allocation_after(-1);
    array_stack_destroy(&stack);
}

static void test_linked_stack_lifo_and_allocation_failure(void)
{
    LinkedStack stack;
    StackItem out;
    linked_stack_init(&stack);
    TEST_ASSERT_FALSE(linked_stack_pop(&stack, &out));
    for (int32_t i = 0; i < 100; i++) {
        TEST_ASSERT_TRUE(linked_stack_push(&stack, stack_item_value(i)));
    }
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(linked_stack_push(&stack, stack_item_value(999)));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(100, stack.size);
    TEST_ASSERT_TRUE(linked_stack_peek(&stack, &out));
    TEST_ASSERT_EQUAL_INT32(99, out.value);
    for (int32_t i = 99; i >= 50; i--) {
        TEST_ASSERT_TRUE(linked_stack_pop(&stack, &out));
        TEST_ASSERT_EQUAL_INT32(i, out.value);
    }
    linked_stack_destroy(&stack);                            /* frees the remaining 50 */
    TEST_ASSERT_TRUE(linked_stack_is_empty(&stack));
}

static void test_simple_queue_fifo_and_false_full(void)
{
    SimpleQueue queue;
    QueueItem out;
    TEST_ASSERT_TRUE(simple_queue_create(&queue, 4));
    TEST_ASSERT_FALSE(simple_queue_dequeue(&queue, &out));
    for (int32_t i = 0; i < 4; i++) {
        TEST_ASSERT_TRUE(simple_queue_enqueue(&queue, queue_item_value(i, i * 10)));
    }
    TEST_ASSERT_FALSE(simple_queue_enqueue(&queue, queue_item_value(9, 0)));   /* truly full */
    TEST_ASSERT_EQUAL_INT32(0, queue.false_full_events);
    TEST_ASSERT_TRUE(simple_queue_dequeue(&queue, &out));
    TEST_ASSERT_EQUAL_INT32(0, out.value);
    TEST_ASSERT_TRUE(simple_queue_dequeue(&queue, &out));
    TEST_ASSERT_EQUAL_INT32(1, out.value);
    /* Two slots are free at the front, but rear is at the end: "false full". */
    TEST_ASSERT_EQUAL_INT32(2, simple_queue_size(&queue));
    TEST_ASSERT_FALSE(simple_queue_enqueue(&queue, queue_item_value(9, 0)));
    TEST_ASSERT_EQUAL_INT32(1, queue.false_full_events);
    TEST_ASSERT_TRUE(simple_queue_dequeue(&queue, &out));
    TEST_ASSERT_TRUE(simple_queue_dequeue(&queue, &out));
    TEST_ASSERT_EQUAL_INT32(3, out.value);
    TEST_ASSERT_TRUE(simple_queue_is_empty(&queue));
    TEST_ASSERT_EQUAL_INT32(0, queue.front);                 /* reset when emptied */
    TEST_ASSERT_TRUE(simple_queue_enqueue(&queue, queue_item_value(5, 0)));
    simple_queue_destroy(&queue);
}

static void test_circular_queue_wraps_and_modes(void)
{
    CircularQueue queue;
    QueueItem out;
    TEST_ASSERT_TRUE(circular_queue_create(&queue, 3, CQ_REJECT_WHEN_FULL));
    TEST_ASSERT_FALSE(circular_queue_dequeue(&queue, &out));
    for (int32_t round = 0; round < 10; round++) {          /* indices wrap many times */
        TEST_ASSERT_TRUE(circular_queue_enqueue(&queue, queue_item_value(round, 0)));
        TEST_ASSERT_TRUE(circular_queue_enqueue(&queue, queue_item_value(round + 100, 0)));
        TEST_ASSERT_TRUE(circular_queue_dequeue(&queue, &out));
        TEST_ASSERT_EQUAL_INT32(round, out.value);
        TEST_ASSERT_TRUE(circular_queue_dequeue(&queue, &out));
        TEST_ASSERT_EQUAL_INT32(round + 100, out.value);
    }
    for (int32_t i = 0; i < 3; i++) {
        circular_queue_enqueue(&queue, queue_item_value(i, 0));
    }
    TEST_ASSERT_TRUE(circular_queue_is_full(&queue));
    TEST_ASSERT_FALSE(circular_queue_enqueue(&queue, queue_item_value(7, 0)));
    circular_queue_destroy(&queue);

    TEST_ASSERT_TRUE(circular_queue_create(&queue, 3, CQ_OVERWRITE_OLDEST));
    for (int32_t i = 0; i < 3 + 5; i++) {                   /* N + k enqueues */
        TEST_ASSERT_TRUE(circular_queue_enqueue(&queue, queue_item_value(i, 0)));
    }
    TEST_ASSERT_EQUAL_INT32(3, queue.count);
    TEST_ASSERT_EQUAL_INT32(5, queue.overwritten);
    for (int32_t position = 0; position < 3; position++) {
        TEST_ASSERT_TRUE(circular_queue_get(&queue, position, &out));
        TEST_ASSERT_EQUAL_INT32(5 + position, out.value);   /* newest three kept, oldest first */
    }
    TEST_ASSERT_FALSE(circular_queue_get(&queue, 3, &out));
    circular_queue_destroy(&queue);
}

static void test_queue_random_operations_match_reference(void)
{
    CircularQueue circular;
    SimpleQueue simple;
    int32_t reference[512];
    int32_t ref_front = 0, ref_back = 0;
    uint32_t seed = 99;
    TEST_ASSERT_TRUE(circular_queue_create(&circular, 64, CQ_REJECT_WHEN_FULL));
    TEST_ASSERT_TRUE(simple_queue_create(&simple, 100000));
    for (int32_t step = 0; step < 20000 && ref_back < 512; step++) {
        QueueItem a, b;
        if (test_random(&seed) % 3 != 0 && ref_back - ref_front < 64) {
            int32_t v = (int32_t)(test_random(&seed) % 1000);
            circular_queue_enqueue(&circular, queue_item_value(v, 0));
            simple_queue_enqueue(&simple, queue_item_value(v, 0));
            reference[ref_back++] = v;
        } else if (ref_back > ref_front) {
            TEST_ASSERT_TRUE(circular_queue_dequeue(&circular, &a));
            TEST_ASSERT_TRUE(simple_queue_dequeue(&simple, &b));
            TEST_ASSERT_EQUAL_INT32(reference[ref_front], a.value);
            TEST_ASSERT_EQUAL_INT32(reference[ref_front], b.value);
            ref_front++;
        }
    }
    circular_queue_destroy(&circular);
    simple_queue_destroy(&simple);
}

/* Review finding 5: a circular queue with capacity 0 used to divide by zero. */
static void test_circular_queue_zero_capacity(void)
{
    CircularQueue q;
    TEST_ASSERT_TRUE(circular_queue_create(&q, 4, CQ_OVERWRITE_OLDEST));
    circular_queue_destroy(&q);
    TEST_ASSERT_FALSE(circular_queue_enqueue(&q, queue_item_value(1, 0)));
    QueueItem out;
    TEST_ASSERT_FALSE(circular_queue_dequeue(&q, &out));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_array_stack_lifo_overflow_underflow);
    RUN_TEST(test_linked_stack_lifo_and_allocation_failure);
    RUN_TEST(test_simple_queue_fifo_and_false_full);
    RUN_TEST(test_circular_queue_wraps_and_modes);
    RUN_TEST(test_queue_random_operations_match_reference);
    RUN_TEST(test_circular_queue_zero_capacity);
    return UNITY_END();
}
