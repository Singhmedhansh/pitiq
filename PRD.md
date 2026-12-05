# PitIQ — Product Requirements Document (revision 2)

Revision 2: engine in ISO C17; native CLI added as a mandatory fallback; strategy reporting, determinism, offline, benchmarking and worker requirements tightened after the Phase 0 review.

## 1. Users and jobs

| User | Situation | What they need |
|---|---|---|
| Faculty evaluator | 10–15 minute live demo and viva | Every syllabus unit used for something real; step through an operation; read the C that runs it; measured complexity |
| Student team | Presenting | Deterministic, replayable scenario presets; a fallback that works with no browser or network |
| Visitor | Opens the public link | Understand a pit strategy and watch a race without instructions |

**Demo-critical path:** Overview → Race Control (start seeded race, force safety car) → Strategy Lab (recommendation recomputes) → DSA Lab (step through the overtake in the doubly linked list) → Performance (heap vs linear benchmark) → Docs.
**Fallback path:** the same story in the native CLI.

## 2. Priorities

**M** mandatory · **S** should have · **O** optional

## 3. Functional requirements

### 3.1 Engine and DSA library

| ID | Requirement | P |
|---|---|---|
| E1 | ISO C17 only (`.c`/`.h`), structs + pointers + functions; `malloc`/`calloc`/`realloc`/`free`; no C++ compiler needed | M |
| E2 | 7 families / 16 implementation variants plus the listed algorithms (DSA_SYLLABUS_MAPPING.md §1), each with its own test file and a documented job in PitIQ | M |
| E3 | Strict warnings as errors on gcc and clang | M |
| E4 | Operation counters on every structure | M |
| E5 | Step traces for DSA Lab replay | M |
| E6 | Static (fixed pool) and dynamic (counted malloc) allocation, with documented ownership for every allocated object | M |
| E7 | Same sources build native CLI, native tests (incl. ASan/UBSan) and WebAssembly | M |
| E8 | Integer / fixed-point simulation: no floating point in the engine | M |

### 3.2 Native CLI (mandatory fallback)

| ID | Requirement | P |
|---|---|---|
| C1 | Start a seeded race with chosen circuit, laps and grid; run to a lap or to the end | M |
| C2 | Show standings (from the doubly linked list) | M |
| C3 | Show a driver's pit-stop history (singly linked list) | M |
| C4 | Show the event queue in pop order and as the heap array / tree | M |
| C5 | Evaluate strategies for a driver: recommended, top K, counts, search label, time | M |
| C6 | Run benchmarks with median, IQR and operation counts | M |
| C7 | Inspect any structure's contents (ASCII drawings for lists, trees, heap, graph, hash buckets) | M |
| C8 | Interactive prompt plus one-shot subcommands; no Node, browser, WASM or network | M |
| C9 | Builds with a single `gcc` command and with CMake | M |

### 3.3 Race simulation

| ID | Requirement | P |
|---|---|---|
| R1 | Race length 10–78 laps; 3 circuits; grid 2–22 cars | M |
| R2 | Soft/medium/hard with pace, degradation and cliff | M |
| R3 | Fuel effect | M |
| R4 | Driver pace and consistency | M |
| R5 | Dirty air and probabilistic overtaking | M |
| R6 | Pit stops with circuit pit-lane loss and variable stationary time | M |
| R7 | Safety car and VSC | M |
| R8 | Weather changes affecting grip | M |
| R9 | Retirements | M |
| R10 | Pause, resume, reset, single-lap step, speed 0.5×–16× | M |
| R11 | Same seed + config ⇒ byte-identical event log, **verified** across gcc, clang, Node WASM and Chrome WASM | M |
| R12 | Manual triggers: force SC, rain, retirement | S |
| R13 | Intermediate / wet compounds | O |

### 3.4 Strategy engine

| ID | Requirement | P |
|---|---|---|
| S1 | N-ary decision tree over (compound, pit lap) | M |
| S2 | Explicit-stack DFS with backtracking | M |
| S3 | Rules: ≥ 2 dry compounds, stint length limits, ≤ 3 stops | M |
| S4 | Bounded search: lap grid, node budget, branch-and-bound with an admissible lower bound | M |
| S5 | Top K kept in a bounded **max-heap** (worst kept strategy at the root) built on the engine's own heap module | M |
| S6 | Report: recommended, alternatives, predicted time, nodes generated / evaluated / rejected by reason, execution time, assumptions, and a **search label**: "Exhaustive within constraints" or "Budget-limited — best found". Never claim global optimality | M |
| S7 | Recompute on SC, VSC, weather change, retirement of the car ahead | M |
| S8 | Runs in a separate strategy worker, in resumable batches; stale searches are cancelled | M |
| S9 | Fixed-rule baseline comparison (fewest legal equal stints; one stop at half distance where it fits) | M |
| S10 | Dynamic-programming baseline | O |

### 3.5 Pages (unchanged from approved plan)

Overview, Race Control, Strategy Lab, DSA Lab, Performance, Circuit Explorer, Docs, explainers — as in revision 1. The DSA Lab shows the **actual C source compiled into the WASM**, with a hash check (ARCHITECTURE.md §8.1).

## 4. Non-functional requirements

| ID | Requirement | Target |
|---|---|---|
| N1 | Race Control frame rate | ≥ 50 fps at 4×, including while a strategy search runs |
| N2 | Strategy search, 53 laps, step 2, ≤ 3 stops | first result < 300 ms in browser |
| N3 | Overview LCP | < 2.5 s on broadband; WASM loaded lazily |
| N4 | WASM size | < 400 KB uncompressed |
| N5 | Accessibility | WCAG 2.1 AA; keyboard operable; reduced motion respected |
| N6 | Responsive | 1440 / 1024 / 768 / 390 |
| N7 | Running cost | ₹0: static Vercel Hobby, no backend, no paid APIs |
| N8 | Offline | After one online visit, every page reloads offline (service worker); plus local `out/` server and native CLI fallbacks |
| N9 | Benchmark honesty | Warm-up, repeated samples, median + IQR, op counts, timer resolution and isolation status shown |

## 5. Out of scope

Real telemetry, real team or driver branding, accounts, server computation, LLM features.

## 6. MVP acceptance

1. All Unity tests pass natively, and under ASan + UBSan, on gcc and clang; allocation-failure sweeps pass.
2. SIM-9 equivalence passes for 20 seeds × 3 circuits.
3. Demo-critical path runs in Chrome (and Firefox/Safari where testable) with no console errors.
4. CLI golden session passes and the CLI builds with one `gcc` command.
5. Every DSA Lab structure passes the visualisation-accuracy test.
6. Offline reload works for every page.
7. Performance op counts are stable across runs; times are measured on the device.
