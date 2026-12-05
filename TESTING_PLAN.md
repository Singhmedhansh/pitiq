# PitIQ — Testing Plan (revision 2: C17 engine)

A test is reported as passing only after it has run; every run's output is saved under `reports/tests/<date>/`. Phase 0 already follows this: `spikes/c17-toolchain/results/`.

## 1. Layers

| Layer | Tool | Where | Gate |
|---|---|---|---|
| C unit tests, one file per module | Unity (ThrowTheSwitch, MIT, vendored in `engine/tests/vendor/unity/`) | native | Phase 1 exit |
| Memory safety | AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer (gcc and clang) | native `asan` build | Phase 1 exit; every engine change |
| Allocation failure | `pitiq_fail_allocation_after(n)` swept over every allocation point of each operation | native | Phase 1 exit |
| Reference comparison | Random operation sequences checked against a simple, obviously-correct reference written in C (e.g. sorted array for BST/AVL/heap, linear array for hash tables) | native | Phase 1 exit |
| Native ↔ WASM equivalence | Same seed and config: gcc, clang, WASM in Node, WASM in headless Chrome; event logs compared byte for byte | Node + Chrome | Phase 2 exit; every engine change after |
| Simulation scenarios | Fixed-seed scenario tests | native | Phase 2 exit |
| CLI | Scripted sessions with expected output (golden files) | native | Phase 2–3 exit |
| Strategy validity and correctness | Rule checks; branch-and-bound vs exhaustive | native | Phase 3 exit |
| TypeScript units | Vitest | Node | Phase 4+ |
| End-to-end + interaction | Playwright driving the system Google Chrome | headless | Phase 5+ |
| Visual regression | Playwright screenshots at 1440 / 1024 / 768 / 390 | headless | Phase 8 |
| Accessibility | axe-core via Playwright + manual keyboard pass | headless + manual | Phase 8 |
| Offline | Load site, go offline, reload every page | headless | Phase 9 |
| Benchmarks | CLI `bench` + in-browser harness | both | Phase 7 |

Unity is compiled as a separate object with its own flags so engine code keeps `-Werror`.

## 2. Tests every data structure gets

1. Create and destroy an empty structure; live allocation count returns to its starting value.
2. Single element; full (bounded structures); every insert position class; every delete position class; search hit and miss; traversal order.
3. **Invalid operations** return an error value and leave the structure unchanged: pop/dequeue/extract on empty, push on full, delete of a missing key, NULL arguments where the header says they are rejected.
4. **Allocation failure** at every allocation point: the operation reports failure, the structure is unchanged and still passes its integrity check, nothing leaks.
5. **Repeated reset**: build → destroy, 1,000 times; no leak, no growth.
6. **Integrity check function** per structure (`dlist_check(list)` etc.) run after every operation in tests.
7. **Operation counters**: counts match hand-computed values on small fixed inputs.

## 3. Structure-specific checks

| Structure | Checks |
|---|---|
| SList | head/tail correct after deletes at head, middle, tail, only node |
| DList | `node->next->prev == node` and `node->prev->next == node` for every node; swap adjacent at head, tail, middle, two-node list; size equals forward count equals backward count |
| CList | one traversal visits each node exactly once; a one-node list points to itself |
| ArrayStack / LinkedStack | overflow (array) and allocation failure (linked) reported, not undefined |
| Undo / redo | new edit clears redo; undo past the start is a no-op |
| SimpleQueue | "false full" reproduced and asserted |
| CircularQueue | wrap-around at capacity; reject and overwrite modes; size after N + k enqueues |
| PriorityQueue | equal times ordered by (class, car, sequence): all 720 insertion orders of a 6-event set give the same pop order |
| BinaryHeap MIN / MAX | heap property after every operation on 100,000 random operations; build-heap agrees with repeated insert |
| Bounded top-K | random streams: retained set equals the K smallest from a sorted reference; root always the largest retained |
| Heap sort / bubble sort | equal to the reference on random, sorted, reversed, all-equal, n = 0 and 1 |
| BST | three delete cases; in-order sorted; height = n on sorted input (documents the worst case) |
| AVL | balance factor in [−1, 1] and stored heights correct after every operation; named tests trigger LL, RR, LR and RL; height ≤ 1.44 log₂(n + 2) |
| N-ary tree | child and sibling links consistent; subtree delete frees every node |
| Traversals | pre/in/post/level order on a fixed hand-drawn tree equal expected sequences |
| GraphList / GraphMatrix | same graph in both forms gives the same BFS and DFS orders |
| BFS / DFS | disconnected graph detected; pit exit reachable from pit entry on every bundled circuit |
| ChainedHash | forced collisions (test hash returning a constant) still correct; rehash preserves contents |
| OpenHash | probing through tombstones; find after erasing a collided key; full-table behaviour |
| FixedPool | acquire to capacity, exhaustion reported, release and reuse; double release detected |

## 4. Simulation, strategy and CLI tests

| ID | Test |
|---|---|
| SIM-1 | Same seed twice ⇒ byte-identical event log |
| SIM-2 | Different seeds ⇒ different logs |
| SIM-3 | Standings list order always equals an independent sort by (laps completed desc, time asc) |
| SIM-4 | Event times popped from the queue never decrease |
| SIM-5 | Every running car completes the race distance or has a retirement event |
| SIM-6 | With noise off, lap time rises with tyre age within a stint |
| SIM-7 | No overtakes while the safety car is out; gaps compress |
| SIM-8 | Pit stop resets tyre age, grows the pit list by one, loss within model bounds |
| SIM-9 | Native gcc, native clang, Node WASM and Chrome WASM event logs identical for 20 seeds × 3 circuits |
| SIM-10 | 1,000 consecutive race create/destroy cycles: zero live allocations afterwards |
| STR-1 | Every returned strategy obeys the compound, stint-length and stop-count rules |
| STR-2 | Small races (≤ 15 laps, lap step 1): pruned search returns the same top K as exhaustive search with pruning off |
| STR-3 | Medium races: same top K as unpruned search, with fewer nodes generated |
| STR-4 | Node budget respected; result labelled "Budget-limited — best found" exactly when the budget binds |
| STR-5 | evaluated + rejected (all reasons) = nodes generated |
| STR-6 | Batched search (any batch size) returns the same result as one unbounded call |
| CLI-1 | Scripted session (`race`, `standings`, `pits`, `events --heap`, `strategy`, `inspect …`, `bench --quick`) matches golden output for a fixed seed |
| CLI-2 | Invalid commands and arguments print a usage message and exit non-zero |
| CLI-3 | Builds and runs with plain `gcc` (no CMake) and with CMake |

## 5. Frontend tests

- Worker protocol round trips; engine load failure shows the error state.
- Struct layout: `web/engine/layout.ts` offsets equal `api_layout_offsets()` reported by the WASM build.
- Race Control: play, pause, step, reset, speed; driver selection updates telemetry; forced safety car turns the flag band yellow.
- Race keeps animating (frame interval < 50 ms) while a strategy search runs in the strategy worker.
- Strategy Lab: edits push to undo; undo/redo restore exact config; result shows its search label and counts.
- **Visualisation accuracy**: for each structure, the nodes rendered (read from `data-` attributes) equal the engine's JSON snapshot for the same state.
- Source panel: displayed C text hash equals `api_source_hash()` for each file.
- Circuit Explorer: rendered BFS/DFS order equals engine output.
- Performance: op counts identical across two runs; timings non-zero; timer resolution and isolation status displayed.
- Responsive: no horizontal scroll at 390 px.

## 6. Benchmark method

- Datasets from fixed seeds; n ∈ {10², 10³, 10⁴, 10⁵} (bubble sort capped at 10⁴).
- Each sample repeats the operation until it lasts ≥ 10 ms; 5 warm-up samples discarded; 21 kept; median and interquartile range reported with operation counts.
- Browser: report `crossOriginIsolated`, measured timer tick, browser and core count. Native: `clock_gettime(CLOCK_MONOTONIC)`.
- No result is written into source code. The Docs "Results" section is generated from a saved run file that records date and machine.

## 7. Commands

```sh
# Unit tests (CMake + CTest)
cmake -S engine -B build && cmake --build build && ctest --test-dir build --output-on-failure

# Same under sanitizers (clang needs its runtime: apt-get install libclang-rt-18-dev)
cmake -S engine -B build-asan -DPITIQ_SANITIZE=ON && cmake --build build-asan && ctest --test-dir build-asan

# One test file with plain gcc
gcc -std=c17 -g -fsanitize=address,undefined -c engine/tests/vendor/unity/unity.c -o unity.o
gcc -std=c17 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -g \
    -Iengine/include -Iengine/tests/vendor/unity \
    engine/src/*/*.c engine/tests/test_dlist.c unity.o -o test_dlist && ./test_dlist

# Native vs WASM equivalence
scripts/build-wasm.sh && node scripts/equivalence.mjs --seeds 20

# Frontend
pnpm -C web test && pnpm -C web e2e
```
