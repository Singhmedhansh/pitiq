/* Tests for the N-ary tree, BST, AVL tree and the four traversals. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/core/memory.h"
#include "pitiq/dsa/avl.h"
#include "pitiq/dsa/bst.h"
#include "pitiq/dsa/nary_tree.h"
#include "pitiq/dsa/traversal.h"

#include <math.h>
#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static LapRecord lap(int64_t time_us)
{
    LapRecord r;
    r.lap_time_us = time_us;
    r.driver_id = 0;
    r.lap = 0;
    return r;
}

static StrategyChoice choice(int32_t start_lap)
{
    StrategyChoice c;
    memset(&c, 0, sizeof c);
    c.compound = COMPOUND_MEDIUM;
    c.stint_start_lap = start_lap;
    return c;
}

/* ----- traversal orders on a fixed, hand-drawn BST -----
 *            50
 *          /    \
 *        30      70
 *       /  \       \
 *     20    40      80
 */
static const int64_t shape[] = {50, 30, 70, 20, 40, 80};

static void keys_of(const Bst *tree, TraversalOrder order, int64_t *keys)
{
    int32_t ids[16];
    int32_t n = bst_traverse(tree, order, ids, 16, NULL);
    for (int32_t i = 0; i < n; i++) {
        keys[i] = shape[ids[i]];          /* ids are given in insertion order */
    }
}

static void test_traversals_on_hand_drawn_bst(void)
{
    Bst tree;
    int64_t keys[6];
    bst_init(&tree);
    for (int i = 0; i < 6; i++) {
        TEST_ASSERT_TRUE(bst_insert(&tree, lap(shape[i])));
    }
    const int64_t pre[] = {50, 30, 20, 40, 70, 80};
    const int64_t in[] = {20, 30, 40, 50, 70, 80};
    const int64_t post[] = {20, 40, 30, 80, 70, 50};
    const int64_t level[] = {50, 30, 70, 20, 40, 80};
    keys_of(&tree, TRAVERSAL_PREORDER, keys);
    TEST_ASSERT_EQUAL_INT64_ARRAY(pre, keys, 6);
    keys_of(&tree, TRAVERSAL_INORDER, keys);
    TEST_ASSERT_EQUAL_INT64_ARRAY(in, keys, 6);
    keys_of(&tree, TRAVERSAL_POSTORDER, keys);
    TEST_ASSERT_EQUAL_INT64_ARRAY(post, keys, 6);
    keys_of(&tree, TRAVERSAL_LEVELORDER, keys);
    TEST_ASSERT_EQUAL_INT64_ARRAY(level, keys, 6);
    bst_destroy(&tree);
}

static void test_bst_insert_search_delete_three_cases(void)
{
    Bst tree;
    bst_init(&tree);
    TEST_ASSERT_NULL(bst_minimum(&tree));
    LapRecord missing = lap(1);
    TEST_ASSERT_FALSE(bst_delete(&tree, &missing));
    for (int i = 0; i < 6; i++) {
        bst_insert(&tree, lap(shape[i]));
    }
    TEST_ASSERT_FALSE(bst_insert(&tree, lap(40)));       /* duplicate refused */
    LapRecord k = lap(40);
    TEST_ASSERT_NOT_NULL(bst_search(&tree, &k));
    TEST_ASSERT_EQUAL_INT64(20, bst_minimum(&tree)->record.lap_time_us);
    TEST_ASSERT_EQUAL_INT32(3, bst_count_below(&tree, 45));
    k = lap(20);
    TEST_ASSERT_TRUE(bst_delete(&tree, &k));             /* leaf */
    k = lap(70);
    TEST_ASSERT_TRUE(bst_delete(&tree, &k));             /* one child */
    k = lap(50);
    TEST_ASSERT_TRUE(bst_delete(&tree, &k));             /* two children (root) */
    TEST_ASSERT_TRUE(bst_check(&tree));
    TEST_ASSERT_EQUAL_INT32(3, tree.size);
    TEST_ASSERT_NULL(bst_search(&tree, &k));
    bst_destroy(&tree);
}

static void test_bst_degenerates_on_sorted_input(void)
{
    Bst tree;
    bst_init(&tree);
    for (int64_t i = 0; i < 2000; i++) {
        bst_insert(&tree, lap(i));
    }
    TEST_ASSERT_EQUAL_INT32(2000, bst_height(tree.root));   /* a list: the worst case */
    TEST_ASSERT_TRUE(bst_check(&tree));
    bst_destroy(&tree);                                      /* iterative: no stack overflow */
}

static void test_bst_allocation_failure(void)
{
    Bst tree;
    bst_init(&tree);
    bst_insert(&tree, lap(5));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(bst_insert(&tree, lap(6)));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_EQUAL_INT32(1, tree.size);
    TEST_ASSERT_TRUE(bst_check(&tree));
    bst_destroy(&tree);
}

static void test_avl_each_rotation_case(void)
{
    Avl tree;
    avl_init(&tree);
    avl_insert(&tree, lap(30)); avl_insert(&tree, lap(20)); avl_insert(&tree, lap(10));   /* LL */
    TEST_ASSERT_EQUAL_INT32(1, tree.rotations_ll);
    TEST_ASSERT_EQUAL_INT64(20, tree.root->record.lap_time_us);
    avl_destroy(&tree);
    avl_init(&tree);
    avl_insert(&tree, lap(10)); avl_insert(&tree, lap(20)); avl_insert(&tree, lap(30));   /* RR */
    TEST_ASSERT_EQUAL_INT32(1, tree.rotations_rr);
    TEST_ASSERT_EQUAL_INT64(20, tree.root->record.lap_time_us);
    avl_destroy(&tree);
    avl_init(&tree);
    avl_insert(&tree, lap(30)); avl_insert(&tree, lap(10)); avl_insert(&tree, lap(20));   /* LR */
    TEST_ASSERT_EQUAL_INT32(1, tree.rotations_lr);
    TEST_ASSERT_EQUAL_INT64(20, tree.root->record.lap_time_us);
    avl_destroy(&tree);
    avl_init(&tree);
    avl_insert(&tree, lap(10)); avl_insert(&tree, lap(30)); avl_insert(&tree, lap(20));   /* RL */
    TEST_ASSERT_EQUAL_INT32(1, tree.rotations_rl);
    TEST_ASSERT_EQUAL_INT64(20, tree.root->record.lap_time_us);
    TEST_ASSERT_TRUE(avl_check(&tree));
    avl_destroy(&tree);
}

/* Every AVL trace snapshot is a whole tree: node count never drops below the size before the insert. */
static void test_avl_trace_snapshots_are_whole_trees(void)
{
    Avl tree;
    Trace trace;
    avl_init(&tree);
    trace_init(&trace, avl_snapshot, &tree, 500);
    tree.trace = &trace;
    const int64_t keys[] = {30, 20, 10, 40, 50, 25, 27, 5, 7};
    for (int32_t i = 0; i < 9; i++) {
        int32_t before = trace.count;
        avl_insert(&tree, lap(keys[i]));
        for (int32_t s = before; s < trace.count; s++) {
            int32_t nodes = 0;
            for (const char *p = trace.steps[s].state_json; (p = strstr(p, "\"lapUs\"")) != NULL; p++) {
                nodes++;
            }
            TEST_ASSERT_TRUE_MESSAGE(nodes >= i, "a rotation snapshot lost part of the tree");
        }
    }
    TEST_ASSERT_TRUE(tree.rotations_ll + tree.rotations_rr + tree.rotations_lr + tree.rotations_rl >= 3);
    tree.trace = NULL;
    trace_destroy(&trace);
    avl_destroy(&tree);
}

static void test_avl_random_ops_match_sorted_array_reference(void)
{
    Avl tree;
    static int64_t reference[3000];
    int32_t ref_size = 0;
    uint32_t seed = 77;
    avl_init(&tree);
    for (int32_t step = 0; step < 20000; step++) {
        int64_t key = (int64_t)(test_random(&seed) % 4000);
        /* reference: keep a sorted array, find by binary search */
        int32_t low = 0, high = ref_size;
        while (low < high) {
            int32_t mid = (low + high) / 2;
            if (reference[mid] < key) low = mid + 1; else high = mid;
        }
        bool present = low < ref_size && reference[low] == key;
        LapRecord record = lap(key);
        if (test_random(&seed) % 3 != 0) {
            TEST_ASSERT_EQUAL(!present, avl_insert(&tree, record));
            if (!present && ref_size < 3000) {
                memmove(&reference[low + 1], &reference[low], sizeof reference[0] * (size_t)(ref_size - low));
                reference[low] = key;
                ref_size++;
            } else if (!present) {
                avl_delete(&tree, &record);               /* keep both the same size */
            }
        } else {
            TEST_ASSERT_EQUAL(present, avl_delete(&tree, &record));
            if (present) {
                memmove(&reference[low], &reference[low + 1], sizeof reference[0] * (size_t)(ref_size - low - 1));
                ref_size--;
            }
        }
        if (step % 211 == 0) {
            TEST_ASSERT_TRUE(avl_check(&tree));
        }
    }
    TEST_ASSERT_EQUAL_INT32(ref_size, tree.size);
    static int32_t ids[3000];
    int32_t n = avl_traverse(&tree, TRAVERSAL_INORDER, ids, 3000, NULL);
    TEST_ASSERT_EQUAL_INT32(ref_size, n);
    double bound = 1.44 * log2((double)ref_size + 2.0);
    TEST_ASSERT_TRUE((double)avl_height(tree.root) <= bound);
    avl_destroy(&tree);
}

static void test_avl_sorted_input_stays_logarithmic(void)
{
    Avl tree;
    avl_init(&tree);
    for (int64_t i = 0; i < 4096; i++) {
        avl_insert(&tree, lap(i));
    }
    TEST_ASSERT_TRUE(avl_check(&tree));
    TEST_ASSERT_TRUE(avl_height(tree.root) <= 13);          /* log2(4096) + 1 */
    LapRecord k = lap(4095);
    TEST_ASSERT_NOT_NULL(avl_search(&tree, &k));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_FALSE(avl_insert(&tree, lap(99999)));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_TRUE(avl_check(&tree));
    TEST_ASSERT_EQUAL_INT32(4096, tree.size);
    avl_destroy(&tree);
}

static void test_nary_tree_links_traversals_and_subtree_delete(void)
{
    NaryTree tree;
    nary_tree_init(&tree);
    NaryNode *root = nary_tree_set_root(&tree, choice(0));
    NaryNode *a = nary_tree_add_child(&tree, root, choice(10));
    NaryNode *b = nary_tree_add_child(&tree, root, choice(20));
    nary_tree_add_child(&tree, root, choice(30));
    nary_tree_add_child(&tree, a, choice(40));
    nary_tree_add_child(&tree, a, choice(50));
    nary_tree_add_child(&tree, b, choice(60));
    TEST_ASSERT_TRUE(nary_tree_check(&tree));
    TEST_ASSERT_EQUAL_INT32(3, nary_tree_height(tree.root));
    int32_t ids[16];
    const int32_t pre[] = {0, 1, 4, 5, 2, 6, 3};
    const int32_t post[] = {4, 5, 1, 6, 2, 3, 0};
    const int32_t level[] = {0, 1, 2, 3, 4, 5, 6};
    TEST_ASSERT_EQUAL_INT32(7, nary_traverse(&tree, TRAVERSAL_PREORDER, ids, 16, NULL));
    TEST_ASSERT_EQUAL_INT32_ARRAY(pre, ids, 7);
    nary_traverse(&tree, TRAVERSAL_POSTORDER, ids, 16, NULL);
    TEST_ASSERT_EQUAL_INT32_ARRAY(post, ids, 7);
    nary_traverse(&tree, TRAVERSAL_LEVELORDER, ids, 16, NULL);
    TEST_ASSERT_EQUAL_INT32_ARRAY(level, ids, 7);
    TEST_ASSERT_EQUAL_PTR(b, nary_tree_find(&tree, 2));
    TEST_ASSERT_NULL(nary_tree_find(&tree, 99));
    TEST_ASSERT_TRUE(nary_tree_delete_subtree(&tree, a));    /* removes 3 nodes */
    TEST_ASSERT_EQUAL_INT32(4, tree.size);
    TEST_ASSERT_TRUE(nary_tree_check(&tree));
    TEST_ASSERT_TRUE(nary_tree_delete_subtree(&tree, nary_tree_find(&tree, 3)));  /* last child */
    TEST_ASSERT_EQUAL_PTR(b, root->last_child);
    TEST_ASSERT_TRUE(nary_tree_check(&tree));
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_NULL(nary_tree_add_child(&tree, root, choice(70)));
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_TRUE(nary_tree_check(&tree));
    nary_tree_destroy(&tree);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_traversals_on_hand_drawn_bst);
    RUN_TEST(test_bst_insert_search_delete_three_cases);
    RUN_TEST(test_bst_degenerates_on_sorted_input);
    RUN_TEST(test_bst_allocation_failure);
    RUN_TEST(test_avl_each_rotation_case);
    RUN_TEST(test_avl_trace_snapshots_are_whole_trees);
    RUN_TEST(test_avl_random_ops_match_sorted_array_reference);
    RUN_TEST(test_avl_sorted_input_stays_logarithmic);
    RUN_TEST(test_nary_tree_links_traversals_and_subtree_delete);
    return UNITY_END();
}
