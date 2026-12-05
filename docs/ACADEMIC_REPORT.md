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

Strategies are found by a depth-first search over the (implicit) N-ary tree of pit plans, using an explicit stack and branch and bound with an admissible lower bound. The best K plans are kept in a bounded max-heap, and the explored part of the tree is recorded as an N-ary tree for display and traversal.

The same C sources build a native command-line program and a WebAssembly module, and the WebAssembly module drives a seven-page web application. In it, every structure can be stepped through, one instrumented step at a time, against its real C source; the source is verified by SHA-256 against the compiled engine.

Correctness is supported by:
- 86 unit tests run under four compiler configurations, including AddressSanitizer and UndefinedBehaviorSanitizer;
- byte-identical event logs from gcc, clang and WebAssembly (120 of 120 comparisons);
- end-to-end tests of the web application, covering accessibility and offline use.

Six benchmarks compare each chosen structure with a simpler alternative. For example, the AVL tree searches 122× faster than an unbalanced BST on 10,000 laps that arrive nearly sorted, and the heap extracts events 28× faster than a linear scan at 10,000 pending events. One comparison, linear against circular queue, shows no consistent difference at the sizes used (0.7× to 1.5×, within run-to-run variation), and the report says so.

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

1. Implement the core data structures of the syllabus (Units I–V) in ISO C17, with documented complexity and memory ownership. §7 lists the syllabus topics not covered.
2. Use each structure for a real job inside one working program, not as a standalone demo.
3. Make the simulation deterministic, so results can be reproduced and tested exactly.
4. Provide a native command-line program (mandatory fallback) and a browser front end that runs the same C code.
5. Visualise each structure from the engine's real state, with the executing C line highlighted.
6. Measure, honestly, what each structure gains over a simpler alternative.

### 1.3 Scope and honesty constraints

The race model is a simplification; the grid uses real 2026 driver and team identities but synthetic performance, and circuit layouts are approximate (§7). Strategy results are never called optimal: the search reports either "exhaustive within constraints" or "budget-limited — best found". Benchmark results are measured at run time, never written in by hand.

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
| III | Queue (simple, circular) | BFS and level-order; engine outbox; rolling telemetry | `dsa/simple_queue.c`, `dsa/circular_queue.c` |
| III | Priority queue | Future race events | `dsa/priority_queue.c` |
| V | Binary heap; heap sort | Event queue; bounded top-K; sorting benchmark samples | `dsa/binary_heap.c`, `dsa/sort.c` |
| IV | Binary tree traversals | Pre-, in-, post-order (recursive), level-order (queue) | `dsa/traversal.c` |
| IV / V | BST (IV), AVL tree (V) | Index of laps by lap time | `dsa/bst.c`, `dsa/avl.c` |
| IV / II | N-ary tree (IV); backtracking and branch and bound with a stack (II) | Strategy decision tree and search | `dsa/nary_tree.c`, `strategy/strategy_search.c` |
| V | Hashing (chaining, open addressing) | Driver and team lookup by code | `dsa/hash_chaining.c`, `dsa/hash_open.c` |
| V | Graphs (list, matrix); BFS, DFS | Circuits; pit-lane reachability | `dsa/graph_*.c` |

Unit numbers follow the syllabus mapping this project was planned against (DSA_SYLLABUS_MAPPING.md): I lists and memory, II stacks, III queues, IV trees, V heaps, AVL trees, graphs and hashing. Counted honestly, that is **7 structure families** (list, stack, queue, heap, tree, graph, hash table) in **16 separate implementations**. The algorithms (sorting, traversals, BFS, DFS, branch and bound) are counted separately. DSA_SYLLABUS_MAPPING.md has the full mapping.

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

JavaScript contains **no** data-structure implementations and none of the simulation or search; it only formats and draws (for example, it sorts chart points and orders queue slots for display). It reads results as JSON snapshots, or reads the per-frame race state directly from a fixed-layout C struct. The struct's offsets are pinned with `_Static_assert` and checked by a unit test.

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
| All times are `int64_t` microseconds; probabilities are integers in parts per 10,000 | No floating-point differences between compilers or platforms |
| Sigmoid and exponential functions are precomputed integer lookup tables | No `exp()` in the engine |
| PCG32 generators seeded with SplitMix64, one stream per purpose (pace, overtakes, incidents, weather, pit crew, strategy choice, retirements) | Turning one feature off does not change the random draws of the others |
| Total order on events | Ties are resolved identically every time |

The result: the same seed gives the same race everywhere. Full race logs are compared natively (gcc and clang) and in WebAssembly for 3 circuits × 20 seeds, and all 120 comparisons are byte-identical (§6).

### 3.4 Memory ownership

Every allocation passes through counting wrappers (`pitiq_malloc` and friends). A test can therefore assert that nothing leaked, and can make the *n*-th allocation fail. The rules are:
- a container owns its nodes;
- `*_destroy()` frees everything;
- a `Race` owns all structures of one race;
- across the WebAssembly boundary, JavaScript owns only the buffers it allocated through `api_alloc`.

Every data-structure module and race creation is tested with allocation failures and must neither leak nor crash. During a race, an allocation failure does not stop the race: lap-index entries that cannot be stored are counted (`lapIndexDropped`), and a test makes every allocation fail mid-race.

---

## 4. Data structures and algorithms in use

### 4.1 Running order: doubly linked list

An overtake swaps two adjacent cars. In a doubly linked list this is O(1), with six pointer writes (see the code; a test checks the counter the function keeps). Swapping two adjacent array elements would also be O(1); the list's real advantage is that every car keeps a stable node, so a retirement unlinks in O(1) and no other car moves.
- An array would need O(n) element shifts for each retirement.
- A singly linked list would need an O(n) walk to find the predecessor.

The Overview page animates the six writes from a trace recorded by the C code.

### 4.2 Event queue: binary min-heap

One extract-min and one or more inserts happen per event, and both cost O(log n). The benchmark compares the heap with an unsorted array, which inserts in O(1) but scans in O(n) to find the earliest. The speedup grows with n: at 100 events the heap is actually slightly slower (0.8×), then 4.7× at 1,000 and 28× at 10,000. A race itself keeps only 20 to 30 pending events; at that size the choice matters little, and the benchmark shows this too.

### 4.3 Lap index: BST against AVL tree

Laps arrive nearly sorted by time (in the benchmark's data, about 1 ms faster each lap as fuel burns off). Sorted input, in either direction, is the worst case for an unbalanced BST. At 10,000 laps:

| Tree | Height | Search (median per run) | Operations |
|---|---|---|---|
| Unbalanced BST | 7,567 | 86.6 ms | 38,226,770 |
| AVL | 14 | 0.708 ms | 123,718 |

The AVL tree pays for this with rotations during insertion. These are counted and shown on the Performance page.

### 4.4 Strategy search: N-ary tree, stack, branch and bound, bounded max-heap

A plan is a sequence of stints, each a (compound, end lap) pair. The choices form an N-ary tree with one level per stint. The search walks this tree *implicitly*: each partial plan is a frame on the explicit stack. The explored nodes are recorded in an N-ary tree (first-child / next-sibling, up to a display limit) for the Strategy Lab's picture and traversals.

**Search.** Iterative depth-first search with an explicit array stack. Being iterative, the search can stop after a batch of nodes and resume exactly where it left off. In the browser it runs in its own Web Worker; batching lets it report progress, honour a node budget and give way to a newer request.

**Rules.** A legal plan uses at least two dry compounds in a dry race, keeps each stint within its compound's maximum length, makes every fresh stint at least 5 laps, and has no more stops than the caller allows (the Strategy Lab allows up to 4, default 3; cars in the race plan with at most 2 more and 3 in total).

**Lower bound.** For a partial plan ending at lap *l*, the bound adds two things to the time so far:
- the remaining laps at base pace plus the driver's offset on the fastest compound (weather included), with no tyre wear and no more stops;
- the fuel effect, from prefix sums in O(1).

Every real completion is at least as slow, so the bound is admissible.

**Pruning.** When the top K is full and `partial + bound ≥ worst kept`, the subtree is skipped.

**Top K.** The best K plans are kept in a *max*-heap of size K, whose root is the worst plan kept. A new plan is accepted or rejected against the root in O(log K) time with O(K) memory.

**Correctness.** An independent brute force on small races (8–15 laps, 1–3 stops) gives the same top-K times as branch and bound, and at 53 laps the search returns the same top K with pruning on and off. In the independent review (§6.2), 400 further randomised comparisons against a brute force found no mismatch, and 1,900 runs confirmed that stopping and resuming gives identical results.

**Value of the search.** The search is compared with a fixed rule, with no search: the fewest stops that give a legal plan, with the remaining laps shared equally (fresh stints at least 5 laps), alternating medium and hard.

| Circuit | Fixed rule | Tree search | Predicted gain | Nodes | Search time (native) |
|---|---|---|---|---|---|
| Monza (53 laps) | 4,442.556 s | 4,434.796 s | 7.760 s | 803,595 | 18.7 ms |
| Silverstone (52 laps) | 4,728.198 s | 4,719.449 s | 8.749 s | 836,160 | 18.9 ms |
| Monaco (78 laps) | 5,911.493 s | 5,893.908 s | 17.585 s | 3,000,098 | 61.7 ms |

These are predicted times under the strategy model, not real-race predictions.

### 4.5 Other structures

- **Circular list:** sectors of a lap. "Next sector" needs no special case at the line.
- **Circular queue:** each car's last 12 sector times. In overwrite mode, the newest replaces the oldest.
- **Array and linked stacks:** undo and redo in the plan editor.
- **Simple queue:** the engine's outbox to the user interface, and BFS.
- **Hash tables:**
  - Chaining uses FNV-1a and doubles the bucket count above load factor 0.75.
  - Open addressing uses linear probing, with tombstones on deletion.
  - On lookup by code, chaining is 815× faster than a linear search along the list at 10,000 entries.
- **Graphs:**
  - Each circuit is stored both as an adjacency list and as an adjacency matrix.
  - BFS uses a queue and DFS an explicit stack.
  - The Circuit Explorer shows the cells each representation reads: O(V + E) against O(V²).
  - Pit-lane reachability (`graph_reachable`, a BFS) is reported with every search in the CLI and the Circuit Explorer.
  - Honestly: the race itself moves cars through the circular sector list. The graph is used to explore and analyse the circuits, not to drive the simulation.
- **Heap sort:** sorts the benchmark's own timing samples. Compared with bubble sort at 5,000 items it is 63× faster (26.1 ms against 0.414 ms).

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
| Unity unit tests, 9 files | Every structure's operations, edge cases, allocation failures; simulation properties (same seed same race, safety-car rules, pit effects, two-compound rule, queued stops obey the current plan, independent random streams, out of memory mid-race); strategy against brute force; a regression test for each review finding | 86/86 pass |
| Four configurations | gcc, clang, gcc + ASan/UBSan, clang + ASan/UBSan | All pass, no sanitizer reports |
| CLI golden test | A scripted session's output matches the recorded one | Pass |
| Native vs WebAssembly | Full-race event logs byte-identical: 3 circuits × 20 seeds × {gcc, clang} | 120/120 identical |
| Web unit tests (Vitest) | C struct layout matches the TypeScript reader; frames match the engine's JSON; displayed C source matches the compiled hashes; a race rebuilt in a second engine with the user's interventions equals the live one | 9/9 pass |
| End-to-end tests (Playwright, headless Chrome) | Every page loads and runs the engine; no serious or critical accessibility violations (axe, WCAG 2.1 AA rules); the faculty demo path; visualization accuracy (tower order equals the engine's list after the order has changed; BFS visits every vertex once); offline; an open tab survives a redeploy | 13/13 pass |
| Offline test | One online visit, then every page with the network cut | All pages pass |

### 6.1 Defects found and fixed

Testing found real defects. Each was fixed and, except the tuning change (4), given a regression test. No test was weakened to pass.

1. **Mid-swap list snapshot looped forever.** Drawing the list in the middle of a swap followed a temporary pointer cycle; AddressSanitizer reported running out of memory. Snapshots now collect nodes safely.
2. **AVL rotation traces were recorded too early.** They were recorded before the rotated subtree was re-attached to its parent, so the picture was wrong. They are now deferred until after the re-attachment.
3. **Pre-race plans broke the two-compound rule.** The planned start tyre was counted as already used, so a soft-soft-soft plan passed. This was found from a screenshot.
4. **Monaco had about 80 on-track passes per race.** Overtaking difficulty was retuned (0.3, 0.6 and 2.2 s).
5. **The strategy baseline was illegal at Monaco.** "One stop at half distance" means 39 laps on mediums, which is past the tyre's limit. Its evaluation returned an error value (−1), and the benchmark subtracted that as a time, reporting a gain of −5,893 s. The baseline was redefined as the fewest legal equal stints, and the benchmark now refuses to compute a gain from an invalid plan.

### 6.2 Independent review

At the end, four reviewers that had not seen the work being written examined the project:
- memory safety and data-structure correctness;
- simulation, strategy search and determinism;
- the WebAssembly boundary and the web application;
- the accuracy of these documents.

They reproduced every finding they marked confirmed. All confirmed findings were fixed; each code fix has a regression test that fails on the old code and passes on the new. The most important were:

| Area | Finding | Fix |
|---|---|---|
| Simulation | A pit stop queued when a car crossed the line could run against a plan replaced in the same instant (safety car, weather, or a plan applied by the user): 167 off-plan stops in 900 test races | The stop re-checks the plan in force when it runs |
| Simulation | Retirements shared the incident random stream, so turning retirements off moved safety cars | Retirements have their own stream |
| Strategy | A plan with laps past the finish was read out of bounds before being rejected; the fixed baseline was often illegal mid-race | Laps validated first; baseline rebuilt on the evaluator's own rules |
| Data structures | Heap overflow in BFS/DFS with parallel edges; DFS memory O(V²) instead of O(V + E); heap and hash tables with capacity 0; open-addressing table growing under insert/erase churn; a circular-list trace snapshot showing a node twice | Simple graphs only, E + 1 stack, capacity checks, rebuild-in-place for tombstones, snapshot after the size update |
| Web | The strategy worker rebuilt the race without the user's interventions; a service-worker update could break open tabs; a search result could be shown under another car's name | Interventions replayed with their event count and clock; updates wait for a reload; results tagged with their car |
| Documents | Several statements did not match the code (probability units, when reachability is checked, which way the benchmark's lap times run, how the N-ary tree is used) | Corrected throughout |

---

## 7. Limitations

- The model omits tyre temperature, track evolution, DRS, slipstream, team orders, blue flags, car setup and driver fatigue. Overtaking is a probability, not a physical model.
- Circuits are simplified, approximate outlines. The 2026 grid is real; driver and car performance is simulated. Nothing here predicts a real race.
- Intermediate and wet tyres are not modelled; rain is a demonstration of re-planning.
- Strategy results depend on the plan grid, the stop limit and the model. They are the best plans *within those constraints*.
- Browser benchmark times depend on the device. The operation counts are the portable comparison.
- **Syllabus topics not covered** (identified by the documentation review against a typical VTU/RVCE syllabus): infix to postfix conversion and postfix evaluation; recursion as a topic in its own right (factorial, Tower of Hanoi); threaded binary trees and expression trees; polynomial and sparse-matrix linked lists; deques and multiple stacks in one array; linear and binary search on arrays; insertion, selection, quick, merge and radix sort; other hash functions and quadratic or double probing.

## 8. Future work

- Intermediate and wet compounds, with a crossover point.
- Undercut and overcut modelled explicitly from the cars around each driver.
- A* search or iterative deepening for the strategy tree, compared with the current depth-first branch and bound.
- A trie for driver-code autocompletion, as a further Unit V structure.
- Graph weights from sector times, with Dijkstra's algorithm for pit-lane timing.

## 9. Conclusion

PitIQ shows the core data structures of the syllabus each doing a job it suits, inside one deterministic program, written in plain C and verified in several independent ways. The measurements support the textbook complexities where the sizes are large enough, and the project reports plainly where they are not. Because everything can be stepped through against its real source, the program also serves as a teaching tool.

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
