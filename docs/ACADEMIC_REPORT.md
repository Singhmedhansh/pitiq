# PitIQ: A Data-Structure-Driven Formula 1 Race Strategy Simulator

**Project-Based Learning report, Data Structures and Applications**
B.E. Computer Science and Engineering (AI & ML), 3rd semester, RV College of Engineering

*Team members, USNs and faculty guide: to be filled in by the team.*

---

## Abstract

PitIQ is a discrete-event simulator of a Formula 1 race, together with a search for pit-stop strategies, written in ISO C17. Every part of the race is held in a data structure chosen for its access pattern:
- pending events in a binary min-heap;
- the running order in a doubly linked list;
- pit-stop history in a singly linked list;
- sectors in a circular list;
- telemetry in a circular queue;
- laps in an AVL tree;
- drivers in hash tables;
- circuits as graphs.

Strategies are found by a depth-first search over an N-ary decision tree, using an explicit stack and branch and bound with an admissible lower bound. The best K plans are kept in a bounded max-heap.

The same C sources build a native command-line program and a WebAssembly module, and the WebAssembly module drives a seven-page web application. In it, every structure can be stepped through line by line against its real C source; the source is verified by SHA-256 against the compiled engine.

Correctness is supported by:
- 70 unit tests run under four compiler configurations, including AddressSanitizer and UndefinedBehaviorSanitizer;
- byte-identical event logs from gcc, clang and WebAssembly (120 of 120 comparisons);
- end-to-end tests of the web application, covering accessibility and offline use.

Six benchmarks compare each chosen structure with a simpler alternative. For example, the AVL tree searches 129× faster than an unbalanced BST on 10,000 laps that arrive in increasing order, and the heap extracts events 34× faster than a linear scan at 10,000 pending events. One comparison, linear against circular queue, shows no measurable difference at the sizes used, and the report says so.

---

## 1. Introduction

### 1.1 Motivation

Data structures are often taught as isolated exercises: a linked list here, a heap there. A race simulation needs many of them at once, each for a different reason.
- The next event must be found quickly among many future ones.
- The running order changes by swapping neighbours.
- A pit strategy is a choice at every stint, which forms a tree.
- A circuit is a graph.

PitIQ makes each such choice explicit and measurable, and lets the reader watch the structure work while the race runs.

### 1.2 Objectives

1. Implement the data structures of the syllabus (Units I–V) in ISO C17, with documented complexity and memory ownership.
2. Use each structure for a real job inside one working program, not as a standalone demo.
3. Make the simulation deterministic, so results can be reproduced and tested exactly.
4. Provide a native command-line program (mandatory fallback) and a browser front end that runs the same C code.
5. Visualise each structure from the engine's real state, with the executing C line highlighted.
6. Measure, honestly, what each structure gains over a simpler alternative.

### 1.3 Scope and honesty constraints

The race model is a simplification; all teams and drivers are fictional, and circuit layouts are approximate (§7). Strategy results are never called optimal: the search reports either "exhaustive within constraints" or "budget-limited — best found". Benchmark results are measured at run time, never written in by hand.

---

## 2. Mapping to the syllabus

| Unit | Topic | Where it is used in PitIQ | Module |
|---|---|---|---|
| I | Pointers, structures, dynamic memory | Counted allocator with failure injection; ownership rules | `core/memory.c` |
| I | Static allocation | Event nodes from a fixed pool with a free list | `core/fixed_pool.c` |
| I | Singly linked list | A driver's pit-stop history | `dsa/slist.c` |
| I | Doubly linked list | Running order; overtakes swap adjacent nodes | `dsa/dlist.c` |
| I | Circular linked list | Sectors of a lap | `dsa/clist.c` |
| II | Stack (array, linked) | Strategy DFS; undo and redo in the plan editor | `dsa/array_stack.c`, `dsa/linked_stack.c` |
| II | Queue (simple, circular) | BFS and level-order; engine outbox; rolling telemetry | `dsa/simple_queue.c`, `dsa/circular_queue.c` |
| II | Priority queue | Future race events | `dsa/priority_queue.c` |
| III | Binary heap; heap sort | Event queue; bounded top-K; sorting benchmark samples | `dsa/binary_heap.c`, `dsa/sort.c` |
| III | Binary tree traversals | Pre-, in-, post-order (recursive), level-order (queue) | `dsa/traversal.c` |
| III/IV | BST, AVL tree | Index of laps by lap time | `dsa/bst.c`, `dsa/avl.c` |
| IV | N-ary tree; backtracking; branch and bound | Strategy decision tree and search | `dsa/nary_tree.c`, `strategy/strategy_search.c` |
| V | Hashing (chaining, open addressing) | Driver and team lookup by code | `dsa/hash_chaining.c`, `dsa/hash_open.c` |
| V | Graphs (list, matrix); BFS, DFS | Circuits; pit-lane reachability | `dsa/graph_*.c` |

Counted honestly, that is **7 structure families** (list, stack, queue, heap, tree, graph, hash table) in **16 separate implementations**. The algorithms (sorting, traversals, BFS, DFS, branch and bound) are counted separately. DSA_SYLLABUS_MAPPING.md has the full mapping.

---

## 3. System design

### 3.1 Architecture

```
          C17 engine (engine/)
   core · dsa · adt · model · sim · strategy · bench
        │                         │
  native build (gcc/clang)   WebAssembly build (clang, wasm32-wasip1)
        │                         │
  pitiq CLI + Unity tests    web workers: race, strategy search, benchmarks
                                  │
                       Next.js static site (7 pages)
```

The engine has no global state. A `Race` owns everything about one race, and a `StrategySearch` owns one search.

The browser runs three engine instances in separate Web Workers:
- the race simulation;
- the strategy search, which runs in batches so it can be paused and resumed;
- the benchmarks.

The page never blocks while these run.

JavaScript contains **no** data-structure or algorithm code. It reads results as JSON snapshots, or reads the per-frame race state directly from a fixed-layout C struct. The struct's offsets are pinned with `_Static_assert` and checked by a unit test.

### 3.2 Discrete-event simulation

The race is a sequence of timestamped events: a car finishing a sector, a pit stop, a safety car, a weather change, a retirement.

```
while race not finished:
    e = extract_min(event_heap)        // O(log n)
    clock = e.time
    apply(e)                           // update lists, trees, queues
    schedule follow-up events          // insert, O(log n) each
```

The heap orders events by the key `(time_us, event_class, car_id, sequence)`. Ties in time are broken by event class, then car, then insertion sequence. This makes the order total and the simulation fully deterministic.

### 3.3 Determinism

| Mechanism | Effect |
|---|---|
| All times are `int64_t` microseconds; probabilities are parts per 2³² | No floating-point differences between compilers or platforms |
| Sigmoid and exponential functions are precomputed integer lookup tables | No `exp()` in the engine |
| PCG32 generators seeded with SplitMix64, one stream per purpose (pace, overtakes, incidents, weather, pit crew) | Turning one feature off does not change the random draws of the others |
| Total order on events | Ties are resolved identically every time |

The result: the same seed gives the same race everywhere. Full race logs are compared natively (gcc and clang) and in WebAssembly for 3 circuits × 20 seeds, and all 120 comparisons are byte-identical (§6).

### 3.4 Memory ownership

Every allocation passes through counting wrappers (`pitiq_malloc` and friends). A test can therefore assert that nothing leaked, and can make the *n*-th allocation fail. The rules are:
- a container owns its nodes;
- `*_destroy()` frees everything;
- a `Race` owns all structures of one race;
- across the WebAssembly boundary, JavaScript owns only the buffers it allocated through `api_alloc`.

Every structure's creation path is tested with allocation failures and must neither leak nor crash.

---

## 4. Data structures and algorithms in use

### 4.1 Running order: doubly linked list

An overtake swaps two adjacent cars. In a doubly linked list this is O(1), with exactly six pointer writes (a test asserts the count). A retirement unlinks a node in O(1).
- An array would need O(n) element shifts for each retirement.
- A singly linked list would need an O(n) walk to find the predecessor.

The Overview page animates the six writes from a trace recorded by the C code.

### 4.2 Event queue: binary min-heap

One extract-min and one or more inserts happen per event, and both cost O(log n). The benchmark compares the heap with an unsorted array, which inserts in O(1) but scans in O(n) to find the earliest. The speedup grows with n: 1.0× at 100 events, 5.6× at 1,000, 34× at 10,000. A race itself keeps only 20 to 30 pending events; at that size the choice matters little, and the benchmark shows this too.

### 4.3 Lap index: BST against AVL tree

As tyres wear, lap times mostly *increase*, so inserting laps in arrival order is close to the worst case for an unbalanced BST. At 10,000 laps:

| Tree | Height | Search (median per run) | Operations |
|---|---|---|---|
| Unbalanced BST | 7,567 | 85.2 ms | 38,226,770 |
| AVL | 14 | 0.661 ms | 123,718 |

The AVL tree pays for this with rotations during insertion. These are counted and shown on the Performance page.

### 4.4 Strategy search: N-ary tree, stack, branch and bound, bounded max-heap

A plan is a sequence of stints, each a (compound, length) pair. The choices form an N-ary tree with one level per stint, stored as first-child / next-sibling.

**Search.** Iterative depth-first search with an explicit array stack. Being iterative, the search can stop after a node budget and resume in the next batch. That keeps the browser responsive, which recursion could not do.

**Rules.** A legal plan has at most 3 stops, uses at least two dry compounds, and keeps each stint within its compound's maximum length.

**Lower bound.** For a partial plan ending at lap *l*, the bound adds three things to the time so far:
- the remaining laps at the fastest compound's pace, with no tyre wear and no more stops;
- the fuel effect, from prefix sums in O(1).

Every real completion is at least as slow, so the bound is admissible.

**Pruning.** When the top K is full and `partial + bound ≥ worst kept`, the subtree is skipped.

**Top K.** The best K plans are kept in a *max*-heap of size K, whose root is the worst plan kept. A new plan is accepted or rejected against the root in O(log K) time with O(K) memory.

**Correctness.** A unit test enumerates every plan on the grid by brute force, independently, and checks that branch and bound returns the same top K.

**Value of the search.** The search is compared with a fixed rule: the fewest equal stints that are legal, alternating medium and hard.

| Circuit | Fixed rule | Tree search | Predicted gain | Nodes | Search time (native) |
|---|---|---|---|---|---|
| Monza (53 laps) | 4,442.411 s | 4,434.796 s | 7.616 s | 803,595 | 17.7 ms |
| Silverstone | 4,728.198 s | 4,719.449 s | 8.749 s | 836,160 | 17.9 ms |
| Monaco (78 laps) | 5,911.493 s | 5,893.908 s | 17.585 s | 3,000,098 | 54.8 ms |

These are predicted times under the strategy model, not real-race predictions.

### 4.5 Other structures

- **Circular list:** sectors of a lap. "Next sector" needs no special case at the line.
- **Circular queue:** each car's last 12 sector times. In overwrite mode, the newest replaces the oldest.
- **Array and linked stacks:** undo and redo in the plan editor.
- **Simple queue:** the engine's outbox to the user interface, and BFS.
- **Hash tables:**
  - Chaining uses FNV-1a and doubles the bucket count above load factor 0.75.
  - Open addressing uses linear probing, with tombstones on deletion.
  - On lookup by code, chaining is 782× faster than a linear search along the list at 10,000 entries.
- **Graphs:**
  - Each circuit is stored both as an adjacency list and as an adjacency matrix.
  - BFS uses a queue and DFS an explicit stack.
  - The Circuit Explorer shows the cells each representation reads: O(V + E) against O(V²).
  - Pit-lane reachability is checked with BFS when the circuit loads.
- **Heap sort:** sorts the benchmark's own timing samples. Compared with bubble sort at 5,000 items it is 69× faster (25.5 ms against 0.372 ms).

---

## 5. Implementation

### 5.1 Engine

| Item | Value |
|---|---|
| Language | ISO C17. No C++ classes, templates, STL, `new` or `delete`, and no C++ compiler |
| Compilers | gcc 13.3, clang 18.1.3 |
| Flags | `-std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Werror` |
| Size | About 11,500 lines (sources, headers, WASM API, CLI) in 43 `.c` files; about 2,300 lines of tests |
| WebAssembly | clang `--target=wasm32-wasip1`, reactor model, about 267 KB; imports only 4 WASI functions |

For readability in a viva, each structure has one header and one source file. Every function's header comment states its purpose, time and space complexity, and ownership. Traceable operations record `(file, line, message, snapshot)` steps, and the web application replays these.

### 5.2 Native program

The `pitiq` CLI runs the whole simulation with scriptable commands: `race`, `standings`, `events heap`, `strategy`, `inspect avl | bfs | matrix | …`, `bench`, and the race-control commands. It is the mandatory fallback and the reference for the equivalence test.

### 5.3 Web application

The web application is Next.js 16 exported as a static site, with React 19 and Motion for animation. Its seven pages are Overview, Race Control, Strategy Lab, DSA Laboratory, Performance Analytics, Circuit Explorer and Documentation.
- The **DSA Laboratory** shows each structure live from the running race, or from short recorded demonstrations. The current C line is highlighted, and the source is verified by SHA-256 against the hashes compiled into the WebAssembly.
- A service worker precaches the complete build, so after one visit the site works offline.
- The build refuses a WebAssembly binary built from sources other than the current ones.
- The layout was checked for horizontal overflow at 1440, 1024, 768 and 390 px.

---

## 6. Testing and verification

| Check | What it shows | Result (2026-12-05) |
|---|---|---|
| Unity unit tests, 9 files | Every structure's operations, edge cases, allocation failures; simulation properties (same seed same race, safety-car rules, pit effects, two-compound rule); strategy against brute force | 70/70 pass |
| Four configurations | gcc, clang, gcc + ASan/UBSan, clang + ASan/UBSan | All pass, no sanitizer reports |
| CLI golden test | A scripted session's output matches the recorded one | Pass |
| Native vs WebAssembly | Full-race event logs byte-identical: 3 circuits × 20 seeds × {gcc, clang} | 120/120 identical |
| Web unit tests (Vitest) | C struct layout matches the TypeScript reader; frames match the engine's JSON; displayed C source matches the compiled hashes | 8/8 pass |
| End-to-end tests (Playwright) | Every page loads and runs the engine; no serious accessibility violations (axe, WCAG 2.1 AA rules); faculty demo path; visualization accuracy; offline | See `reports/` |
| Offline test | One online visit, then every page with the network cut | All pages pass |

### 6.1 Defects found and fixed

Testing found real defects. Each was fixed and given a regression test; no test was weakened to pass.

1. **Mid-swap list snapshot looped forever.** Drawing the list in the middle of a swap followed a temporary pointer cycle; AddressSanitizer reported running out of memory. Snapshots now collect nodes safely.
2. **AVL rotation traces were recorded too early.** They were recorded before the new node was linked to its parent, so the picture was wrong. They are now deferred until after the link.
3. **Pre-race plans broke the two-compound rule.** The planned start tyre was counted as already used, so a soft-soft-soft plan passed. This was found from a screenshot.
4. **Monaco had about 80 on-track passes per race.** Overtaking difficulty was retuned (0.3, 0.6 and 2.2 s).
5. **The strategy baseline was illegal at Monaco.** "One stop at half distance" means 39 laps on mediums, which is past the tyre's limit. Its evaluation returned an error value (−1), and the benchmark subtracted that as a time, reporting a gain of −5,893 s. The baseline was redefined as the fewest legal equal stints, and the benchmark now refuses to compute a gain from an invalid plan.

---

## 7. Limitations

- The model omits tyre temperature, track evolution, DRS, slipstream, team orders, blue flags, car setup and driver fatigue. Overtaking is a probability, not a physical model.
- Circuits are simplified, approximate outlines. Teams and drivers are fictional. Nothing here predicts a real race.
- Intermediate and wet tyres are not modelled; rain is a demonstration of re-planning.
- Strategy results depend on the plan grid, the stop limit and the model. They are the best plans *within those constraints*.
- Browser benchmark times depend on the device. The operation counts are the portable comparison.

## 8. Future work

- Intermediate and wet compounds, with a crossover point.
- Undercut and overcut modelled explicitly from the cars around each driver.
- A* search or iterative deepening for the strategy tree, compared with the current depth-first branch and bound.
- A trie for driver-code autocompletion, as a further Unit V structure.
- Graph weights from sector times, with Dijkstra's algorithm for pit-lane timing.

## 9. Conclusion

PitIQ shows each data structure in the syllabus doing a job it suits, inside one deterministic program, written in plain C and verified in several independent ways. The measurements support the textbook complexities where the sizes are large enough, and the project reports plainly where they are not. Because everything can be stepped through against its real source, the program also serves as a teaching tool.

## References

1. T. H. Cormen, C. E. Leiserson, R. L. Rivest, C. Stein. *Introduction to Algorithms*, 3rd ed., MIT Press, 2009. Heaps, binary search trees, hashing, graph search.
2. G. M. Adelson-Velsky, E. M. Landis. "An algorithm for the organization of information", *Soviet Mathematics Doklady*, 3, 1962. AVL trees.
3. E. Horowitz, S. Sahni, S. Anderson-Freed. *Fundamentals of Data Structures in C*, 2nd ed., Universities Press. Course text.
4. M. E. O'Neill. "PCG: A Family of Simple Fast Space-Efficient Statistically Good Algorithms for Random Number Generation", Harvey Mudd College, HMC-CS-2014-0905, 2014.
5. A. H. Land, A. G. Doig. "An automatic method of solving discrete programming problems", *Econometrica*, 28(3), 1960. Branch and bound.
6. ISO/IEC 9899:2018, *Programming languages — C* (C17).
7. WebAssembly System Interface (WASI), preview 1, and WASI SDK 25.

## Appendix: where the evidence is

| Evidence | Location |
|---|---|
| Unit test logs, four configurations | `reports/tests/2026-12-05/` |
| Native benchmark run | `reports/bench/2026-12-05/native-gcc-release.txt` |
| Browser benchmark run | `reports/bench/2026-12-05/browser-quick-chrome.json` |
| Responsive screenshots | `reports/responsive/2026-12-05/` |
| Decisions and defect log | `DEVELOPMENT_STATUS.md` |
