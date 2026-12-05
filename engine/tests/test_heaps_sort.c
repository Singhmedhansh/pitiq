/* Tests for the binary heap (min and max), priority queue, top-K and sorting. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/binary_heap.h"
#include "pitiq/dsa/priority_queue.h"
#include "pitiq/dsa/sort.h"

#include <stdlib.h>
#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static HeapItem item(int64_t primary, int32_t payload)
{
    HeapItem h;
    memset(&h, 0, sizeof h);
    h.primary = primary;
    h.payload = payload;
    h.sequence = (uint32_t)payload;
    return h;
}

static int compare_int64(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static void test_min_heap_random_ops_keep_invariant_and_match_reference(void)
{
    BinaryHeap heap;
    int64_t reference[4096];          /* reference: an unsorted array, minimum found by scanning */
    int32_t ref_size = 0;
    uint32_t seed = 5;
    TEST_ASSERT_TRUE(binary_heap_create(&heap, HEAP_MIN, 4, 0));
    for (int32_t step = 0; step < 100000; step++) {
        if ((test_random(&seed) % 3 != 0 || ref_size == 0) && ref_size < 4096) {
            int64_t key = (int64_t)(test_random(&seed) % 500);
            TEST_ASSERT_TRUE(binary_heap_insert(&heap, item(key, step)));
            reference[ref_size++] = key;
        } else {
            int32_t min_index = 0;
            for (int32_t i = 1; i < ref_size; i++) {
                if (reference[i] < reference[min_index]) {
                    min_index = i;
                }
            }
            HeapItem out;
            TEST_ASSERT_TRUE(binary_heap_extract(&heap, &out));
            TEST_ASSERT_EQUAL_INT64(reference[min_index], out.primary);
            reference[min_index] = reference[ref_size - 1];
            ref_size--;
        }
        if (step % 97 == 0) {
            TEST_ASSERT_TRUE(binary_heap_check(&heap));
        }
    }
    TEST_ASSERT_EQUAL_INT32(ref_size, heap.size);
    binary_heap_destroy(&heap);
}

static void test_max_heap_and_build_heap(void)
{
    BinaryHeap built, inserted;
    HeapItem items[257];
    uint32_t seed = 11;
    for (int32_t i = 0; i < 257; i++) {
        items[i] = item((int64_t)(test_random(&seed) % 1000), i);
    }
    TEST_ASSERT_TRUE(binary_heap_create(&built, HEAP_MAX, 8, 0));
    TEST_ASSERT_TRUE(binary_heap_create(&inserted, HEAP_MAX, 8, 0));
    TEST_ASSERT_TRUE(binary_heap_build(&built, items, 257));
    for (int32_t i = 0; i < 257; i++) {
        binary_heap_insert(&inserted, items[i]);
    }
    TEST_ASSERT_TRUE(binary_heap_check(&built));
    int64_t previous = INT64_MAX;
    for (int32_t i = 0; i < 257; i++) {                     /* both give the same descending order */
        HeapItem a, b;
        TEST_ASSERT_TRUE(binary_heap_extract(&built, &a));
        TEST_ASSERT_TRUE(binary_heap_extract(&inserted, &b));
        TEST_ASSERT_EQUAL_INT64(a.primary, b.primary);
        TEST_ASSERT_TRUE(a.primary <= previous);
        previous = a.primary;
    }
    HeapItem none;
    TEST_ASSERT_FALSE(binary_heap_extract(&built, &none));
    TEST_ASSERT_FALSE(binary_heap_peek(&built, &none));
    TEST_ASSERT_FALSE(binary_heap_replace_root(&built, item(1, 1)));
    binary_heap_destroy(&built);
    binary_heap_destroy(&inserted);
}

static void test_heap_growth_failure_and_capacity_limit(void)
{
    BinaryHeap heap;
    TEST_ASSERT_TRUE(binary_heap_create(&heap, HEAP_MIN, 2, 0));
    binary_heap_insert(&heap, item(5, 0));
    binary_heap_insert(&heap, item(3, 1));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(binary_heap_insert(&heap, item(1, 2)));   /* growth fails: unchanged */
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(2, heap.size);
    TEST_ASSERT_TRUE(binary_heap_check(&heap));
    binary_heap_destroy(&heap);
    TEST_ASSERT_TRUE(binary_heap_create(&heap, HEAP_MAX, 2, 3));
    TEST_ASSERT_TRUE(binary_heap_insert(&heap, item(1, 0)));
    TEST_ASSERT_TRUE(binary_heap_insert(&heap, item(2, 1)));
    TEST_ASSERT_TRUE(binary_heap_insert(&heap, item(3, 2)));
    TEST_ASSERT_FALSE(binary_heap_insert(&heap, item(4, 3)));   /* max_capacity reached */
    binary_heap_destroy(&heap);
}

/* Bounded max-heap keeps the K smallest keys; the root is the largest kept. */
static void test_bounded_max_heap_top_k_matches_sorted_reference(void)
{
    enum { K = 5, N = 3000 };
    BinaryHeap top;
    int64_t all[N];
    uint32_t seed = 21;
    TEST_ASSERT_TRUE(binary_heap_create(&top, HEAP_MAX, K, K));
    for (int32_t i = 0; i < N; i++) {
        all[i] = (int64_t)(test_random(&seed) % 100000);
        HeapItem candidate = item(all[i], i);
        if (top.size < K) {
            binary_heap_insert(&top, candidate);
        } else {
            HeapItem worst;
            binary_heap_peek(&top, &worst);
            if (binary_heap_compare(&top, &candidate, &worst) > 0) {   /* smaller key than the worst kept */
                binary_heap_replace_root(&top, candidate);
            }
        }
        HeapItem root;
        binary_heap_peek(&top, &root);
        for (int32_t j = 0; j < top.size; j++) {
            TEST_ASSERT_TRUE(top.items[j].primary <= root.primary);     /* root is the worst kept */
        }
    }
    qsort(all, N, sizeof all[0], compare_int64);   /* reference only: allowed in tests */
    for (int32_t k = K - 1; k >= 0; k--) {
        HeapItem out;
        TEST_ASSERT_TRUE(binary_heap_extract(&top, &out));
        TEST_ASSERT_EQUAL_INT64(all[k], out.primary);
    }
    binary_heap_destroy(&top);
}

/* All 720 insertion orders of 6 tied events must give the same pop order. */
static void permute(int32_t *a, int32_t k, int32_t n, int32_t *runs)
{
    if (k == n) {
        PriorityQueue queue;
        TEST_ASSERT_TRUE(priority_queue_create(&queue, 2));
        /* (time, class, car) — events 0..5; sequence follows insertion order */
        const int64_t time[6] = {100, 100, 100, 100, 50, 100};
        const int32_t cls[6] = {3, 0, 3, 2, 3, 3};
        const int32_t car[6] = {4, -1, 1, 4, 9, 2};
        for (int32_t i = 0; i < n; i++) {
            priority_queue_push(&queue, time[a[i]], cls[a[i]], car[a[i]], a[i]);
        }
        const int32_t expected[6] = {4, 1, 3, 2, 5, 0};
        for (int32_t i = 0; i < n; i++) {
            HeapItem out;
            TEST_ASSERT_TRUE(priority_queue_pop(&queue, &out));
            TEST_ASSERT_EQUAL_INT32(expected[i], out.payload);
        }
        priority_queue_destroy(&queue);
        (*runs)++;
        return;
    }
    for (int32_t i = k; i < n; i++) {
        int32_t t = a[k]; a[k] = a[i]; a[i] = t;
        permute(a, k + 1, n, runs);
        t = a[k]; a[k] = a[i]; a[i] = t;
    }
}

static void test_priority_queue_tie_breaking_all_720_orders(void)
{
    int32_t order[6] = {0, 1, 2, 3, 4, 5};
    int32_t runs = 0;
    permute(order, 0, 6, &runs);
    TEST_ASSERT_EQUAL_INT32(720, runs);
}

static void test_priority_queue_same_key_fifo_by_sequence(void)
{
    PriorityQueue queue;
    TEST_ASSERT_TRUE(priority_queue_create(&queue, 4));
    for (int32_t i = 0; i < 20; i++) {
        priority_queue_push(&queue, 7, 1, 1, i);           /* identical keys */
    }
    for (int32_t i = 0; i < 20; i++) {
        HeapItem out;
        priority_queue_pop(&queue, &out);
        TEST_ASSERT_EQUAL_INT32(i, out.payload);            /* first in, first out */
    }
    TEST_ASSERT_EQUAL_INT32(0, priority_queue_size(&queue));
    priority_queue_destroy(&queue);
}

static void fill(SortItem *items, int32_t n, int kind, uint32_t *seed)
{
    for (int32_t i = 0; i < n; i++) {
        items[i].id = i;
        switch (kind) {
        case 0: items[i].key = (int64_t)(test_random(seed) % 1000); break;   /* random */
        case 1: items[i].key = i; break;                                     /* sorted */
        case 2: items[i].key = n - i; break;                                 /* reversed */
        default: items[i].key = 42; break;                                   /* all equal */
        }
    }
}

static int compare_sort_items(const void *a, const void *b)
{
    const SortItem *x = a, *y = b;
    if (x->key != y->key) return x->key < y->key ? -1 : 1;
    return (x->id > y->id) - (x->id < y->id);
}

static void test_heap_sort_and_bubble_sort_match_reference(void)
{
    static SortItem a[2000], b[2000], reference[2000];
    uint32_t seed = 3;
    const int32_t sizes[] = {0, 1, 2, 17, 2000};
    for (int kind = 0; kind < 4; kind++) {
        for (int s = 0; s < 5; s++) {
            int32_t n = sizes[s];
            fill(a, n, kind, &seed);
            memcpy(b, a, sizeof a[0] * (size_t)n);
            memcpy(reference, a, sizeof a[0] * (size_t)n);
            OpCounters heap_counters, bubble_counters;
            counters_reset(&heap_counters);
            counters_reset(&bubble_counters);
            heap_sort(a, n, &heap_counters, NULL);
            bubble_sort(b, n, &bubble_counters);
            if (n > 0) {
                qsort(reference, (size_t)n, sizeof reference[0], compare_sort_items);
            }
            for (int32_t i = 0; i < n; i++) {
                TEST_ASSERT_EQUAL_INT64(reference[i].key, a[i].key);
                TEST_ASSERT_EQUAL_INT32(reference[i].id, a[i].id);
                TEST_ASSERT_EQUAL_INT32(reference[i].id, b[i].id);
            }
            TEST_ASSERT_TRUE(sort_is_sorted(a, n));
            if (kind == 1 && n > 1) {
                TEST_ASSERT_EQUAL_INT64(n - 1, bubble_counters.comparisons);  /* early exit: one pass */
            }
            if (kind == 0 && n == 2000) {
                TEST_ASSERT_TRUE(bubble_counters.comparisons > 10 * heap_counters.comparisons);
            }
        }
    }
}

/* Review findings 2 and 3: a heap with capacity 0 and a negative build count. */
static void test_heap_after_destroy_and_bad_build(void)
{
    BinaryHeap heap;
    TEST_ASSERT_TRUE(binary_heap_create(&heap, HEAP_MIN, 4, 0));
    binary_heap_destroy(&heap);
    /* Used to "grow" from 0 to 0 and write past a 1-byte block. */
    TEST_ASSERT_TRUE(binary_heap_insert(&heap, item(5, 0)));
    TEST_ASSERT_TRUE(binary_heap_insert(&heap, item(3, 1)));
    HeapItem out;
    TEST_ASSERT_TRUE(binary_heap_extract(&heap, &out));
    TEST_ASSERT_EQUAL_INT64(3, out.primary);
    TEST_ASSERT_FALSE(binary_heap_build(&heap, NULL, -3));
    TEST_ASSERT_EQUAL_INT32(1, heap.size);
    binary_heap_destroy(&heap);
    HeapItem three[3] = {item(9, 0), item(1, 1), item(4, 2)};
    TEST_ASSERT_TRUE(binary_heap_build(&heap, three, 3));      /* build on a destroyed heap */
    TEST_ASSERT_TRUE(binary_heap_check(&heap));
    binary_heap_destroy(&heap);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_min_heap_random_ops_keep_invariant_and_match_reference);
    RUN_TEST(test_max_heap_and_build_heap);
    RUN_TEST(test_heap_growth_failure_and_capacity_limit);
    RUN_TEST(test_bounded_max_heap_top_k_matches_sorted_reference);
    RUN_TEST(test_priority_queue_tie_breaking_all_720_orders);
    RUN_TEST(test_priority_queue_same_key_fifo_by_sequence);
    RUN_TEST(test_heap_sort_and_bubble_sort_match_reference);
    RUN_TEST(test_heap_after_destroy_and_bad_build);
    return UNITY_END();
}
