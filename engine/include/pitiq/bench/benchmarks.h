/*
 * benchmarks.h — the six measured comparisons of the Performance page.
 *
 * Each case runs two implementations on the SAME generated input (fixed
 * seed), so only the data structure or algorithm differs. For every input
 * size it records:
 *   - operation counts of one run (deterministic: identical on every machine)
 *   - allocations made during one run
 *   - wall-clock time: warm-up runs are discarded, then `samples` timed
 *     samples are taken; each sample repeats the run enough times to last
 *     at least ~10 ms (so a coarse timer still gives a usable number) and is
 *     divided by the repetition count. Median and interquartile range are
 *     reported.
 * Nothing is hardcoded: every number comes from running the code now.
 */
#ifndef PITIQ_BENCH_BENCHMARKS_H
#define PITIQ_BENCH_BENCHMARKS_H

#include "pitiq/core/json_writer.h"

#include <stdbool.h>
#include <stdint.h>

#define BENCH_CASE_COUNT 6
#define BENCH_MAX_SIZES 3

typedef enum BenchCase {
    BENCH_LOOKUP = 0,       /* linked-list search vs hash table */
    BENCH_EVENTS = 1,       /* linear scan for the next event vs binary heap */
    BENCH_TREES = 2,        /* BST vs AVL search on nearly sorted lap times */
    BENCH_SORT = 3,         /* bubble sort vs heap sort */
    BENCH_STRATEGY = 4,     /* fixed-rule baseline vs tree search (speed AND quality) */
    BENCH_QUEUES = 5        /* linear queue (with compaction) vs circular queue */
} BenchCase;

typedef struct BenchOptions {
    int32_t samples;        /* timed samples per measurement (odd number recommended) */
    int32_t warmups;
    int64_t min_sample_ns;  /* each sample lasts at least this long */
    bool    quick;          /* smaller sizes for a fast demonstration */
} BenchOptions;

BenchOptions bench_default_options(void);
int32_t      bench_size_count(BenchCase which, bool quick);
int32_t      bench_size(BenchCase which, int32_t size_index, bool quick);
const char  *bench_case_key(BenchCase which);

/* Runs one case at one size and writes a JSON object with both results. */
bool bench_run(BenchCase which, int32_t size_index, const BenchOptions *options, JsonWriter *out);

/* Describes the cases (titles, complexities, method) as JSON. */
void bench_describe(JsonWriter *out, bool quick);

/* Smallest non-zero step of the clock, measured now (nanoseconds). */
int64_t bench_timer_resolution_ns(void);

#endif
