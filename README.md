# PitIQ

PitIQ is a Formula 1 race strategy simulator built for the RVCE 3rd-semester CSE (AI & ML) Data Structures and Applications project-based learning course.

Every part of the race is held in a data structure written in ISO C17, chosen for how it is used:
- a binary min-heap decides which event happens next;
- a doubly linked list holds the running order;
- an N-ary tree with an explicit stack searches for pit strategies;
- an AVL tree indexes every lap;
- graphs model each circuit.

The same C code runs in two places. A native command-line program serves as the mandatory fallback. A WebAssembly build drives a seven-page web application, where each structure can be stepped through, one instrumented step at a time, against its real C source.

The model uses the real 2026 F1 grid (snapshot: 5 December 2026), with fully simulated performance and race conditions. It is not official F1 telemetry. Roster source: [Formula 1 drivers](https://www.formula1.com/en/drivers); Rafael Camara’s #51 is recorded on the [2026 Brazilian GP starting grid](https://www.formula1.com/en/results/2026/races/1299/brazil/starting-grid).

## What is in the repository

| Path | What it is |
|---|---|
| `engine/` | The C17 engine: 43 `.c` files in `engine/src/`, each with its header in `engine/include/pitiq/` (`sector.h` is a header-only type) |
| `engine/cli/` | The native command-line program (`pitiq`) |
| `engine/tests/` | 86 Unity test cases in 9 files, plus golden-output CLI tests |
| `engine/api/pitiq_api.c` | The functions exported to JavaScript (WASM build only) |
| `web/` | Next.js static site; `web/public/pitiq.wasm` is the compiled engine |
| `scripts/` | Test runner, WASM build, native-vs-WASM equivalence check, table generators |
| `docs/` | Build guide, faculty demo guide, viva guide, benchmark guide, troubleshooting, academic report |
| `reports/` | Saved evidence: test logs, benchmark runs, responsive screenshots |
| `*.md` (root) | Planning documents: brief, PRD, architecture, syllabus mapping, simulation model, design system, testing plan, roadmap, status log |

## Quick start

**Native program.** Needs gcc or clang and CMake; there is no other dependency.

```sh
cmake -S engine -B build && cmake --build build
./build/pitiq
pitiq> race laps 10; standings; events heap; strategy VER
```

**No CMake?** One line with gcc:

```sh
gcc -std=c17 -O2 -Iengine/include -Iengine/generated $(find engine/src -name '*.c') engine/cli/*.c -lm -o pitiq
```

**Web application.** Needs Node 22. The engine binary is already in `web/public/`.

```sh
cd web && npm ci && npm run build && npm run serve   # http://localhost:4173
```

**All tests.** This runs gcc and clang, each with and without AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
sh scripts/run-engine-tests.sh
```

Full instructions are in [docs/BUILD.md](docs/BUILD.md).

## The seven pages

1. **Overview**: the live race, plus two step-through explainers (an overtake in the linked list; the event heap).
2. **Race Control**: a full race with timing tower, map, events, lap chart, and safety car, VSC, rain and retirement controls.
3. **Strategy Lab**: tree search over pit-stop plans (branch and bound, top-K with a bounded max-heap), the search tree, and a plan editor with undo and redo.
4. **DSA Laboratory**: 14 entries across Units I–V, live engine state or recorded demonstrations, a step player, the C source with highlighted lines, complexity and operation counts.
5. **Performance**: six "simple vs chosen structure" benchmarks, measured in your browser (median, IQR, exact operation counts).
6. **Circuit Explorer**: BFS and DFS on three circuit graphs, adjacency list against adjacency matrix.
7. **Documentation**: these documents and the academic report.

The site works offline after one visit, through a service worker that precaches the whole build.

## Honesty rules this project follows

- **Strategy results are never called "optimal".** They are reported as "exhaustive within constraints" or "budget-limited, best found".
- **Benchmarks are measured, not written down.** They report the median and IQR after warm-ups, with exact operation counts and the timer resolution.
- **The engine is integer-only and deterministic.** Full races give byte-identical event logs natively (gcc and clang) and in WebAssembly: 120/120 comparisons over 3 circuits × 20 seeds (`node scripts/equivalence.mjs`).
- **Every C source file's SHA-256 is compiled into the WASM, plus one fingerprint of all headers and the API file.** The web build refuses a binary built from other sources, and the DSA Laboratory shows whether the source it displays matches the compiled engine.

## Deployment

`web/vercel.json` is prepared: it is a static export and sets cross-origin isolation headers for precise benchmark timers. The site has **not** been deployed.
