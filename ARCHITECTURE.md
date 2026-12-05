# PitIQ — Architecture (revision 2: pure C17 engine)

Revision 2 replaces the C++ engine with ISO C17 at the faculty's requirement, adds a native CLI, and applies the technical corrections from the Phase 0 review. The frontend and design direction are unchanged.

## 1. Shape of the system

```
┌──────────────────────────────── Browser ───────────────────────────────────┐
│ Next.js (static export) + React + TypeScript                               │
│  Overview · Race Control · Strategy Lab · DSA Lab · Performance ·          │
│  Circuit Explorer · Docs · Remotion explainers                             │
│        │ commands / frames                     │ requests / results        │
│  ┌─────▼───────────────────────┐   ┌───────────▼──────────────────────┐    │
│  │ Simulation worker           │   │ Strategy worker                  │    │
│  │  pitiq.wasm instance #1     │──▶│  pitiq.wasm instance #2          │    │
│  │  race engine, DSA snapshots │ race-state snapshot (bytes)          │    │
│  │  benchmarks                 │   │  tree search in bounded batches  │    │
│  └─────────────────────────────┘   └──────────────────────────────────┘    │
│ Service worker: precaches the app shell, JS, CSS, fonts and pitiq.wasm     │
└────────────────────────────────────────────────────────────────────────────┘
        ▲ static files only — Vercel Hobby (₹0), no server, no keys

┌──────────── Laptop, no Node / browser / internet needed ────────────┐
│ pitiq (native CLI) ← same C17 sources, built with gcc or CMake      │
│ race · standings · pit history · event heap · strategies · bench ·  │
│ inspect any structure                                               │
└─────────────────────────────────────────────────────────────────────┘
```

One set of `.c`/`.h` files builds three things: the native CLI, the native test and sanitizer binaries, and `pitiq.wasm`. No C++ compiler is involved anywhere.

## 2. Repository layout

```
pitiq/                       (as built; revised in Phase 9)
├─ engine/
│  ├─ include/pitiq/         one header per module; every .h has a matching .c in src/
│  │  ├─ core/      memory  counters  pcg32  json_writer  trace  fixed_pool  clock
│  │  ├─ dsa/       slist  dlist  clist  array_stack  linked_stack
│  │  │             simple_queue  circular_queue  binary_heap  priority_queue
│  │  │             nary_tree  bst  avl  traversal  sort
│  │  │             graph_list  graph_matrix  graph_search  hash_chaining  hash_open  items
│  │  ├─ adt/       tyre  pit_stop  race_event  sector  driver  strategy_plan  lap_record
│  │  ├─ model/     lookup_tables  tyre_model  weather_model  lap_time_model
│  │  ├─ sim/       circuit  race_engine  lab_demos
│  │  ├─ strategy/  strategy_search  strategy_editor
│  │  └─ bench/     benchmarks         (shared by the CLI and the WASM build)
│  ├─ src/          same tree, the .c files
│  ├─ api/pitiq_api.c         C ABI exported to JavaScript (WASM build only)
│  ├─ cli/          main.c  commands.c  print_structures.c  cli.h
│  ├─ tests/        test_<area>.c (Unity), test_support.c, vendor/unity/, cli/ golden session
│  ├─ generated/    source_hashes.h (SHA-256 of every .c, embedded in the WASM)
│  └─ CMakeLists.txt         targets: pitiq_core (lib), pitiq (CLI), test_*, cli_tests; PITIQ_SANITIZE option
├─ web/             Next.js static export (see §8); public/pitiq.wasm is committed and checked against the sources
├─ scripts/         build-wasm.sh  run-engine-tests.sh  equivalence.mjs  gen_lookup_tables.py  gen_source_hashes.py
├─ reports/         saved test, benchmark and screenshot evidence, by date
├─ spikes/c17-toolchain/      Phase 0 validation (kept as evidence)
└─ docs/            guides and the academic report; root *.md are the planning documents
```

## 3. C coding conventions (viva-readable)

- ISO C17, compiled with `-std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Werror` on both gcc and clang.
- One data structure per `.h`/`.c` pair. The header holds the struct, the function prototypes, and a comment block per function stating purpose, time and space complexity, and ownership.
- Names are full words: `dlist_swap_adjacent(list, front_node, back_node)`, not `dl_swp(l,a,b)`.
- Pointer updates are written one per line with a comment, so they can be read aloud in a viva.
- No function-like macros except the `EXPORT` attribute in `api/`. No `void *` generic containers in taught code: each structure stores a concrete type (e.g. `DriverRef`, `RaceEvent`, `LapRecord`). Where the engine needs the same structure for two element types, the element type is a small struct with a `kind` field rather than a macro-generated copy.
- Functions that allocate return `bool` or a pointer and leave the structure unchanged on failure.
- `static` for every helper not in a header.
- Standard library: `malloc`, `calloc`, `realloc`, `free`, `memcpy`, `memset`, `<stdint.h>`, `<stdbool.h>`, `<stddef.h>`, and `<stdio.h>` in the CLI only. No `qsort`, `bsearch` or `<search.h>` — those would stand in for the taught algorithms.

## 4. Memory ownership

Every allocation goes through `pitiq_malloc` / `pitiq_calloc` / `pitiq_realloc` / `pitiq_free` (`core/memory.c`), which count live and total allocations and can inject a failure after *n* allocations for testing. The full per-structure ownership table lives in DSA_SYLLABUS_MAPPING.md §7. The rules:

1. **A container owns its nodes.** `*_destroy()` frees every node; the caller frees the container struct only if the caller allocated it.
2. **A container does not own its payload pointers** unless its header says so. Standings, hash tables and the strategy tree hold references to drivers owned by `Race`.
3. **`Race` owns everything for one race**: drivers, pit-stop lists, the event heap, telemetry buffers, lap-time trees, circuit graph. `race_destroy()` tears it all down; a reset is destroy + create, tested 1,000 times in a row for leaks.
4. **Event nodes come from a `FixedPool`** (a static array with a free list) — the static-allocation demonstration. Pit stops, tree nodes and hash entries use dynamic allocation.
5. **Across the JS boundary**, JavaScript owns nothing inside WASM memory except buffers it obtained from `api_alloc` and must return with `api_free`. Snapshot buffers returned by the engine are owned by the engine and valid until the next call that names them.

## 5. Race engine (discrete-event, integer time)

All simulated time is an `int64_t` count of **microseconds**. No floating point is used in the engine; see SIMULATION_MODEL.md §8.

```
loop until race finished or step budget used:
  event ← priority_queue_pop(&race->events)          # binary heap, MIN order,
                                                     # key (time_us, event_class, car_id, sequence)
  race->clock_us ← event.time_us
  switch event.type:
    SECTOR_END:  car->sector ← car->sector->next                  # circular linked list
                 sector_time ← lap_time_model(…) + traffic + noise (integer)
                 if overtake succeeds: dlist_swap_adjacent(&standings, behind, ahead)   # O(1)
                 circular_queue_push_overwrite(&car->telemetry, sector_time)
                 schedule next SECTOR_END or PIT_ENTRY
    PIT_ENTRY:   slist_append(&car->pit_history, pit_stop)       # singly linked list
    SAFETY_CAR / VSC / WEATHER / RETIREMENT: update state; post STRATEGY_REQUEST
  simple_queue_push(&race->outbox, frame_delta)                  # simple queue → UI / CLI
```

Ties are broken by `(event_class, car_id, sequence)`; `sequence` is a counter assigned at insertion, so ordering never depends on heap internals.

## 6. Strategy engine

### 6.1 Search

```
tree: root = (lap now, current compound, tyre age); each child = (next compound, pit lap)
stack ← array_stack with root
while stack not empty and nodes_generated < node_budget:
    node ← pop
    if violates rules(node):                    rejected[rule]++ ; continue
    if node.partial_time + lower_bound(node) ≥ top_k_worst():  rejected[bound]++ ; continue
    if node is complete strategy:  evaluated++ ; top_k_offer(node)
    else push children in reverse order (deterministic)
```

### 6.2 Top-K ranking: bounded max-heap

The K best (lowest predicted time) strategies are kept in the same `binary_heap` module configured in **MAX order** with capacity K:

- While fewer than K strategies are held: insert, O(log K).
- Afterwards: the root is the *worst* retained strategy. A new strategy is accepted only if it is faster than the root; then the root is replaced and sifted down, O(log K). Otherwise it is discarded in O(1).
- `top_k_worst()` (the pruning threshold above) is the root, O(1). Until the heap is full the threshold is +∞, so no branch is pruned against an incomplete list.
- At the end the K items are extracted and reversed to list fastest first.

### 6.3 What the result claims

| Search outcome | Label shown | Claim |
|---|---|---|
| Finished within the node budget | **Exhaustive within constraints** | Best strategy *on the explored grid* (lap step *g*, ≤ S stops, rule set, deterministic model). Branch-and-bound only removes branches that provably cannot enter the top K, because the lower bound is admissible. |
| Stopped by the node budget | **Budget-limited — best found** | Best of the strategies examined; better ones may exist on the grid. |
| Any outcome | — | Never "globally optimal": the grid, stop limit and model are restrictions. |

Branch-and-bound correctness is validated by comparing against exhaustive search with pruning disabled on small races (TESTING_PLAN.md STR-2, STR-3).

### 6.4 Keeping the UI responsive

- Strategy search runs in its **own worker** with its own WASM instance, so the race keeps animating.
- The search is **resumable in batches**: `api_strategy_step(search, max_nodes)` advances the explicit stack by at most `max_nodes` and returns. The worker loops in batches of ~5,000 nodes, checking between batches for a newer request; a stale search is abandoned and freed.
- The native CLI uses the same functions with an unlimited batch.

## 7. JavaScript ↔ WebAssembly boundary (validated in Phase 0)

| Data | Frequency | Mechanism |
|---|---|---|
| Inputs (config, seeds, benchmark datasets) | per command | JS writes into a buffer from `api_alloc`, passes pointer + length |
| Race frame (positions, gaps, tyres) | every tick | fixed-layout C struct array read with `DataView`; layout pinned with `_Static_assert(offsetof…)` in C and mirrored in `web/engine/layout.ts`, checked by a test |
| Structure snapshots and step traces | on demand | compact JSON from `core/json_writer.c` |
| Race state → strategy worker | per request | `api_race_snapshot()` serialises to a byte buffer, transferred between workers |

The Phase 0 module had **zero imports**. Benchmark timing will add one WASI import (`clock_time_get`), supplied by a ~20-line shim backed by `performance.now()`.

## 8. Frontend (unchanged from approved plan)

Next.js 15 static export, React 19, TypeScript strict, CSS Modules with design tokens, Motion, selective React Bits, `@remotion/player` explainers fed by engine traces (licence permitting), D3 scale/shape for charts. Pages and layouts as in DESIGN_SYSTEM.md.

### 8.1 Showing the real C source in the DSA Lab

C files carry region markers in ordinary comments:

```c
/* @lab:begin dlist_swap_adjacent */
void dlist_swap_adjacent(DList *list, DListNode *front, DListNode *back)
{
    …
}
/* @lab:end */
```

`scripts/extract-source-regions.ts` runs before `next build`:
1. Reads exactly the `.c` files listed in the WASM build's source list (from CMake), not a separate copy.
2. Extracts each region with its file name and line numbers into a generated TypeScript module.
3. Writes a SHA-256 of each source file into `engine/generated/source_hashes.h`, which is compiled into the WASM; at startup the app compares `api_source_hash(file)` with the hash of the text it displays and shows a warning if they ever differ.
4. Fails the build if a region referenced by the DSA Lab is missing.

### 8.2 Offline support

Static export alone does not survive an offline reload, so:
- A hand-written **service worker** (`web/public/sw.js`, ~80 lines) precaches the app shell, every hashed JS/CSS chunk, the fonts and `pitiq.wasm` from a manifest generated at build time. Cache name includes the build ID; old caches are deleted on activate.
- Strategy: cache-first for hashed assets, network-first with cache fallback for HTML.
- Registered only in production builds; works on `localhost` and HTTPS.
- **Local fallbacks:** `pnpm serve` serves the `out/` folder from a laptop, and the native CLI needs nothing but the compiled binary.

### 8.3 Benchmark timing honesty

WebAssembly does not escape browser timer limits: `performance.now()` is coarsened (about 100 µs in Chrome without cross-origin isolation, about 5 µs with it). Therefore:
- The site sends `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp` (via `vercel.json`) to get the finer timer; the Performance page reads `crossOriginIsolated` and measures the actual tick size, and displays both.
- Each sample loops the operation until it lasts ≥ 10 ms; 5 warm-up samples are discarded; 21 samples are kept; the page shows median, IQR and operation counts.
- Operation counts are deterministic and are the primary comparison; times are shown as "measured on this device".
- The native CLI `bench` command uses ISO C `timespec_get(TIME_UTC)` (core/clock.c; no POSIX dependency) and the same harness code, so it prints the same statistics.
- As built, the browser Quick mode uses 7 samples, 2 warm-ups and a 2 ms minimum sample; Full mode uses 21 / 5 / 10 ms as above.

## 9. Builds

```sh
# Native CLI, plain gcc (no CMake needed)
gcc -std=c17 -O2 -Wall -Wextra -Wpedantic -Iengine/include \
    engine/src/*/*.c engine/cli/*.c -o pitiq

# CMake
cmake -S engine -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
ctest --test-dir build                                    # Unity tests
cmake -S engine -B build-asan -DPITIQ_SANITIZE=ON && cmake --build build-asan && ctest --test-dir build-asan

# WebAssembly (clang + WASI SDK 25 sysroot; no Emscripten)
scripts/build-wasm.sh      # clang --target=wasm32-wasip1 -std=c17 -Os -mexec-model=reactor …
```

## 10. Trade-offs

| Decision | Chosen | Alternative | Why |
|---|---|---|---|
| Engine language | ISO C17 | C++17 | Faculty requirement; also makes memory ownership explicit for the viva |
| Time representation | int64 microseconds, fixed-point model | double seconds | Native and WASM results must match exactly; floats are not relied on for that |
| WASM toolchain | clang + WASI sysroot | Emscripten | Emscripten not downloadable here; output has no JS glue and zero imports |
| Strategy concurrency | separate worker + resumable batches | search inside sim worker | A long search must not stall the race animation |
| Top-K | bounded max-heap | min-heap of all candidates | O(log K) per candidate, O(K) memory, worst kept item at the root for pruning |
| Generic containers | concrete element types | `void *` + element size | Readable in a viva; no casting |
| Step-through | record trace, replay | pause real execution | Deterministic and rewindable |
| Offline | service worker + local server + CLI | static export only | Static export does not survive an offline reload |

## 11. Risks

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| Fixed-point model loses fidelity (rounding drift over 78 laps) | Medium | Low | Microsecond resolution; rounding is round-half-even in one helper; property test bounds drift |
| Integer overflow in time arithmetic | Low | High | int64 µs gives ±292,000 years; UBSan in all test runs; checked multiplication helper for coefficients |
| Benchmark times too close to timer tick | High | Medium | Batched samples ≥ 10 ms, cross-origin isolation, op counts as primary metric, limits shown on page |
| Two WASM instances double memory | Low | Low | ~64 KB code + < 8 MB heap each |
| Remotion licence | Medium | Medium | Free for ≤ 3 people; educational institutions need written permission. Fallback: Motion-driven SVG explainers with the same content |
| Scope vs semester | High | High | MVP cut-line in DEVELOPMENT_ROADMAP.md; CLI makes the engine demonstrable early |
| C readability vs performance | Low | Medium | Readability wins; benchmarks compare algorithms, not micro-optimisations |
| Demo-day network failure | Medium | High | Service worker, local `out/` server, native CLI |
