/* Tests for core: counted memory, fixed pool, JSON writer, PCG32, trace. */
#include "unity.h"
#include "test_support.h"

#include "pitiq/core/fixed_pool.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/memory.h"
#include "pitiq/core/pcg32.h"
#include "pitiq/core/trace.h"

#include <string.h>

void setUp(void) { leak_check_begin(); }
void tearDown(void) { leak_check_end(); }

static void test_memory_counts_and_failure_injection(void)
{
    int64_t before = pitiq_live_allocations();
    void *a = pitiq_malloc(10);
    void *b = pitiq_calloc(4, 4);
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_NOT_NULL(b);
    TEST_ASSERT_EQUAL_INT64(before + 2, pitiq_live_allocations());
    void *c = pitiq_realloc(a, 100);
    TEST_ASSERT_NOT_NULL(c);
    TEST_ASSERT_EQUAL_INT64(before + 2, pitiq_live_allocations());
    pitiq_fail_allocation_after(0);
    TEST_ASSERT_NULL(pitiq_malloc(8));
    TEST_ASSERT_NULL(pitiq_realloc(c, 1000));   /* old block must survive */
    pitiq_fail_allocation_after(1);
    void *d = pitiq_malloc(8);
    TEST_ASSERT_NOT_NULL(d);
    TEST_ASSERT_NULL(pitiq_malloc(8));
    pitiq_fail_allocation_after(-1);
    pitiq_free(c);
    pitiq_free(b);
    pitiq_free(d);
    pitiq_free(NULL);
    TEST_ASSERT_EQUAL_INT64(before, pitiq_live_allocations());
}

static void test_fixed_pool_acquire_release_exhaust(void)
{
    static FixedPool pool;                   /* static storage: no malloc at all */
    fixed_pool_init(&pool);
    TEST_ASSERT_TRUE(fixed_pool_check(&pool));
    int32_t taken[EVENT_POOL_CAPACITY];
    for (int32_t i = 0; i < EVENT_POOL_CAPACITY; i++) {
        taken[i] = fixed_pool_acquire(&pool);
        TEST_ASSERT_EQUAL_INT32(i, taken[i]);
    }
    TEST_ASSERT_EQUAL_INT32(-1, fixed_pool_acquire(&pool));   /* exhausted */
    TEST_ASSERT_TRUE(fixed_pool_check(&pool));
    TEST_ASSERT_TRUE(fixed_pool_release(&pool, 7));
    TEST_ASSERT_FALSE(fixed_pool_release(&pool, 7));          /* double release detected */
    TEST_ASSERT_FALSE(fixed_pool_release(&pool, -1));
    TEST_ASSERT_FALSE(fixed_pool_release(&pool, EVENT_POOL_CAPACITY));
    TEST_ASSERT_NULL(fixed_pool_get(&pool, 7));
    TEST_ASSERT_EQUAL_INT32(7, fixed_pool_acquire(&pool));    /* reused */
    TEST_ASSERT_EQUAL_INT32(EVENT_POOL_CAPACITY, pool.peak_used);
    TEST_ASSERT_TRUE(fixed_pool_check(&pool));
}

static void test_json_writer_shapes_and_escapes(void)
{
    JsonWriter w;
    TEST_ASSERT_TRUE(json_init(&w));
    json_begin_object(&w);
    json_key_int(&w, "a", -42);
    json_key_string(&w, "s", "q\"b\\n\n");
    json_key(&w, "arr");
    json_begin_array(&w);
    json_int(&w, 1);
    json_bool(&w, true);
    json_null(&w);
    json_begin_object(&w);
    json_end_object(&w);
    json_end_array(&w);
    json_key(&w, "raw");
    json_raw(&w, "{\"x\":1}");
    json_key_int(&w, "big", INT64_MIN);
    json_end_object(&w);
    TEST_ASSERT_FALSE(w.failed);
    TEST_ASSERT_EQUAL_STRING("{\"a\":-42,\"s\":\"q\\\"b\\\\n\\n\",\"arr\":[1,true,null,{}],\"raw\":{\"x\":1},\"big\":-9223372036854775808}", w.text);
    json_destroy(&w);
}

static void test_json_writer_grows_and_reports_failure(void)
{
    JsonWriter w;
    TEST_ASSERT_TRUE(json_init(&w));
    json_begin_array(&w);
    for (int i = 0; i < 1000; i++) {
        json_int(&w, i);
    }
    json_end_array(&w);
    TEST_ASSERT_FALSE(w.failed);
    TEST_ASSERT_TRUE(w.length > 3000);
    json_destroy(&w);
    TEST_ASSERT_TRUE(json_init(&w));          /* fresh 256-byte buffer must grow */
    pitiq_fail_allocation_after(0);
    json_begin_array(&w);
    for (int i = 0; i < 1000; i++) {
        json_int(&w, i);
    }
    pitiq_fail_allocation_after(-1);
    TEST_ASSERT_TRUE(w.failed);
    json_destroy(&w);
}

static void test_pcg32_reference_values_and_ranges(void)
{
    Pcg32 rng;
    pcg32_seed(&rng, 2026u, 1u);
    TEST_ASSERT_EQUAL_UINT32(831089821u, pcg32_next(&rng));  /* value checked in Phase 0 by Python reference */
    pcg32_seed(&rng, 42u, 54u);
    /* Reference output of the PCG32 demo program (pcg32-global-demo), seed 42, stream 54 */
    TEST_ASSERT_EQUAL_HEX32(0xa15c02b7u, pcg32_next(&rng));
    TEST_ASSERT_EQUAL_HEX32(0x7b47f409u, pcg32_next(&rng));
    for (int i = 0; i < 10000; i++) {
        int64_t v = pcg32_range(&rng, -5, 5);
        TEST_ASSERT_TRUE(v >= -5 && v <= 5);
        TEST_ASSERT_TRUE(pcg32_below(&rng, 7) < 7);
    }
    TEST_ASSERT_EQUAL_UINT32(0, pcg32_below(&rng, 0));
    TEST_ASSERT_EQUAL_INT64(3, pcg32_range(&rng, 3, 3));
    int hits = 0;
    for (int i = 0; i < 10000; i++) {
        hits += pcg32_chance(&rng, 2500);
    }
    TEST_ASSERT_INT_WITHIN(300, 2500, hits);
}

typedef struct Counter { int value; } Counter;
static void counter_snapshot(const void *structure, JsonWriter *out)
{
    json_begin_object(out);
    json_key_int(out, "value", ((const Counter *)structure)->value);
    json_end_object(out);
}

static void test_trace_records_steps_and_snapshots(void)
{
    Counter c = {0};
    Trace t;
    trace_init(&t, counter_snapshot, &c, 3);
    trace_step(NULL, __FILE__, __LINE__, "ignored", -1, -1);  /* NULL trace is a no-op */
    for (int i = 0; i < 5; i++) {
        c.value = i;
        trace_step(&t, "src/dsa/x.c", 10 + i, "step", i, -1);
    }
    TEST_ASSERT_EQUAL_INT32(3, t.count);
    TEST_ASSERT_TRUE(t.truncated);
    TEST_ASSERT_EQUAL_STRING("x.c", t.steps[0].source_file);
    TEST_ASSERT_EQUAL_STRING("{\"value\":2}", t.steps[2].state_json);
    JsonWriter w;
    json_init(&w);
    trace_to_json(&t, &w);
    TEST_ASSERT_NOT_NULL(strstr(w.text, "\"line\":11"));
    json_destroy(&w);
    trace_destroy(&t);
}

/* Review finding 11: writing after json_destroy used to loop forever. */
static void test_json_writer_after_destroy(void)
{
    JsonWriter w;
    TEST_ASSERT_TRUE(json_init(&w));
    json_destroy(&w);
    json_begin_object(&w);
    json_key_int(&w, "x", 1);
    json_end_object(&w);
    TEST_ASSERT_TRUE(w.failed);
    json_destroy(&w);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_memory_counts_and_failure_injection);
    RUN_TEST(test_fixed_pool_acquire_release_exhaust);
    RUN_TEST(test_json_writer_shapes_and_escapes);
    RUN_TEST(test_json_writer_grows_and_reports_failure);
    RUN_TEST(test_pcg32_reference_values_and_ranges);
    RUN_TEST(test_trace_records_steps_and_snapshots);
    RUN_TEST(test_json_writer_after_destroy);
    return UNITY_END();
}
