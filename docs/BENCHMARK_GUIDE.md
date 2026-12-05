# Benchmark guide

PitIQ compares each chosen data structure against a simpler one doing the same job. The harness is C (`engine/src/bench/benchmarks.c`) and is shared by the native program and the browser, so both measure the same code in the same way.

## The six comparisons

| Case | A (simpler) | B (chosen) | Expected | Size |
|---|---|---|---|---|
| `lookup` | Linear search along a doubly linked list | Hash table (separate chaining) | O(n) vs O(1) expected | entries |
| `events` | Unsorted array, linear scan for the earliest | Binary min-heap | O(n) vs O(log n) per extract | pending events |
| `trees` | Binary search tree (laps arrive nearly sorted) | AVL tree | O(n) vs O(log n) per search when skewed | laps |
| `sort` | Bubble sort | Heap sort | O(n²) vs O(n log n) | items |
| `strategy` | Fixed rule (no search) | Tree search with branch and bound | Speed **and** quality of the plan | circuit |
| `queues` | Linear queue that shifts its items when falsely full | Circular queue | Amortised O(1) both; constant factors | capacity |

The exact sizes for each mode are listed by `bench quick` in the CLI and on the Performance page.

## Method

1. **Same input for both.** Each case generates its data from a fixed seed. Where both answer the same question (every case except `strategy`, where the two plans are *meant* to differ), the answers are compared and the page reports any mismatch.
2. **Warm-up.** The first runs are discarded: 5 in full mode, 2 in quick mode.
3. **Long samples.** Each sample repeats the operation until it has lasted at least 10 ms (2 ms in quick mode), then divides by the repetition count. This makes the timer's resolution irrelevant.
4. **Many samples.** 21 in full mode, 7 in quick mode. They are sorted with the engine's own heap sort.
5. **Robust statistics.** The report gives the **median** and the **interquartile range** (25th–75th percentile), never the mean or the best run.
6. **Exact operation counts.** Comparisons, node visits, element moves and probes are counted by the C code itself. They are machine-independent and repeat exactly.
7. **Allocations and leaks.** Allocations per run are counted, and anything still allocated after a case is reported as a leak.

## Timers

| Where | Clock | Resolution |
|---|---|---|
| Native | ISO C `timespec_get(TIME_UTC)` | Measured at start-up; 27 ns on the development machine |
| Browser | `performance.now()` through the WASI `clock_time_get` shim | About 5 µs with cross-origin isolation, about 100 µs without (browser policy) |

Both pages show the resolution they measured. The browser also shows whether the page is cross-origin isolated.

## Running

**Browser:** open **Performance**, choose Quick or Full, and press **Run all benchmarks**. You can re-run a single case, and **Download results (JSON)** saves everything with the settings and environment.

**Native:**
```
./build/pitiq
pitiq> bench quick          # all cases, quick mode
pitiq> bench trees          # one case, full mode
```
Build with `-DCMAKE_BUILD_TYPE=Release` for meaningful native times.

## Saved results

| File | What |
|---|---|
| `reports/bench/2026-12-05/native-gcc-release.txt` | Full native run, gcc 13.3 Release build |
| `reports/bench/2026-12-05/browser-quick-chrome.json` | Quick run in headless Chrome |

Both files were produced after the independent review's fixes (the final engine). Where B is far slower than A (the strategy search against a fixed rule), the CLI prints "B N× slower" instead of a ratio near zero.

## Results of the saved native run (median per run)

| Case, largest size | A | B | A ÷ B |
|---|---|---|---|
| lookup, 10,000 | 46.7 ms | 57.3 µs | 815× |
| events, 10,000 | 36.6 ms | 1.29 ms | 28× |
| trees, 10,000 laps | 86.6 ms (BST height 7,567) | 708 µs (AVL height 14) | 122× |
| sort, 5,000 | 26.1 ms | 414 µs | 63× |
| queues, 256 / 1,024 / 4,096 | 1.33 / 1.81 / 1.79 ms | 1.79 / 1.83 / 1.21 ms | 0.7× / 1.0× / 1.5× (no consistent difference) |

**Strategy:** the search costs far more time than the fixed rule (about 19 ms against 3 µs at Monza; 62 ms at Monaco), and finds better plans:
- Monza: 7.8 s faster than the fixed rule;
- Silverstone: 8.7 s faster;
- Monaco: 17.6 s faster.

These are predicted race times under the strategy model, not measurements of a real race.

## Reading the results honestly

- **Small sizes can favour the simple structure.** At 100 pending events the linear scan is slightly faster than the heap (0.8×). The heap's advantage shows only as n grows.
- **No consistent difference is a result too.** The circular queue's benefit is avoiding the occasional shift. At these capacities the linear queue shifts only about 100 to 400 times per 100,000 operations (fewer at larger capacities). The measured ratio swings between 0.7× and 1.5× from size to size, which is run-to-run variation, not an effect. The operation counts (about 149,000 against 100,000) show the real, small extra work.
- **The BST case is a worst case by construction.** The benchmark's laps get about 1 ms faster each lap (fuel burning off), so they arrive nearly sorted. Sorted input in either direction degenerates a BST into a list. With random insertion order, a BST would be much closer to the AVL tree.
- **Times are for this machine and this browser.** The operation counts are the portable comparison.
