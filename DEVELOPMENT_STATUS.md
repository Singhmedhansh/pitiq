# PitIQ — Development Status

Recovery file: if context is lost, read this file, then the Phase 0 documents, then continue at "Next actions".

## Decisions log
| Date | Decision | Reason |
|---|---|---|
| 2026-12-05 | Explainers built with Motion + SVG, not Remotion | Team size / institution status unconfirmed; Remotion free licence covers ≤3 people and needs written permission for educational institutions. Approved fallback. |
| 2026-12-05 | WASM toolchain: clang + WASI SDK 25 sysroot at /home/claude/toolchain | Emscripten unreachable; validated in Phase 0 |

## Phase status
| Phase | Status | Evidence |
|---|---|---|
| 0 | Done (rev 2) | spikes/c17-toolchain/results/ |
| 1 | Done | engine tests (68 Unity cases at the end of Phase 1; 85 after the Phase 9 review fixes) + CLI tests; gcc+clang, ASan+UBSan |
| 2 | Done | race engine, 3 circuits, CLI, WASM build (about 268 KB now), native-vs-WASM 120/120 identical |
| 3 | Done | strategy search: STR-1..6 incl. independent brute force; undo/redo editor |
| 4–8 | Done | see the phase sections below |
| 9 | Done, except deployment (prepared, not deployed: awaiting approval) | see Phase 9 and the independent review below |

## Unresolved issues
- none open

## Defects found and fixed
- JSON snapshot of the doubly linked list taken mid-swap looped forever (pointer cycle during rewiring) -> snapshot now collects nodes from head/tail/active nodes without revisiting; regression test added.
- AVL rotation trace steps were recorded before the parent link was updated (subtree briefly unreachable) -> rotations are traced after re-attachment; regression test added.
- Strategy display tree could omit the best strategy (display limit) -> paths of kept strategies are always recorded.
- Clang -Wsign-conversion on enum assignment (wasm build) -> explicit cast.

## Next actions
- Awaiting the user's review of the final screenshots and report, and approval before any push or deployment.
- Optional, if wanted: the syllabus topics listed as not covered in docs/ACADEMIC_REPORT.md §7 (infix/postfix with a stack is the most likely viva topic).

## How to resume
- Engine: `cmake -S engine -B build && cmake --build build && (cd build && ctest)`; all configs: `scripts/run-engine-tests.sh`
- WASM: `scripts/build-wasm.sh` (toolchain at /home/claude/toolchain); equivalence: `node scripts/equivalence.mjs`
- CLI demo: `build/pitiq --seed 2026 "race laps 10; standings"`

## Documentation updates (APPLIED in Phase 9)
- SIMULATION_MODEL §3: overtaking difficulty tuned after first full-race runs: Monza 0.3 s, Silverstone 0.6 s, Monaco 2.2 s (was 0.2/0.4/1.4) — Monaco produced ~80 on-track passes per race with 1.4 s.
- SIMULATION_MODEL §3: only the passing car pays a time cost (100 ms); the passed car's already-scheduled event is not moved.
- SIMULATION_MODEL §5: under a safety car, cars far behind drive at racing pace until 0.8 s behind the car ahead (field compression); the queue leader runs at 160 % lap time.
- SIMULATION_MODEL §7: wet-contact retirement modelled as +0.2 %/lap for cars that have attempted an overtake.
- Pit stop decisions: each car plans with the strategy engine at the start (70 % best, 20 % 2nd, 10 % 3rd plan for variety) and re-plans on SC/VSC/weather.
- ARCHITECTURE: benchmarks live in engine/src/bench (shared by CLI and WASM).
- clang sanitizer runtime needed `apt-get install libclang-rt-18-dev`.

## Phase 6 — DSA Laboratory and Circuit Explorer (done, 2026-12-05)
- /lab/: 14 catalogue entries across Units I–V; live engine snapshots, labelled demonstration traces (14 scenarios), live trace capture from the running race, step player, C source with SHA-256 verification against the compiled engine, complexity table, operation counters, BST/AVL traversal playback from the C traversal functions.
- /circuits/: 3 circuits; BFS/DFS on adjacency list or matrix, run in C (graph_search.c) and replayed; search tree, hop distances, frontier size, list-vs-matrix cost counted in C, pit connectivity, adjacency list and matrix tables, C source.
- Defect fixed: switching structure in the Lab showed the previous structure's live snapshot (stale state); snapshots are now keyed by structure and car.
- Added @lab region graph_neighbours (comment-only C change); WASM rebuilt; tests 4 configs pass; equivalence re-run.

## Defect found in Phase 7 (fixed)
- The Performance page showed "tree search found a plan -5893.908 s faster" at Monaco. Cause: the fixed baseline "one stop at half distance" is an ILLEGAL plan at Monaco (78 laps; a 39-lap medium stint exceeds the tyre's maximum stint), so strategy_evaluate_plan returned -1, and the benchmark subtracted -1 as if it were a time.
- Fix: strategy_fixed_one_stop -> strategy_fixed_baseline: a fixed rule (no search) using the fewest equal stints of the REMAINING laps that every tyre can legally run, alternating medium/hard (one stop at half distance where it fits, e.g. Monza from the start). The benchmark and CLI now refuse to report a gain when either plan is invalid (JSON predictedGainUs = null).
- Regression test test_fixed_baseline_is_legal_on_every_circuit (all 3 circuits, several mid-race states).
- CLI golden file regenerated: the single changed line is the baseline line (mid-race at lap 12: M-32 H-53 instead of M-26 H-53). Race output otherwise unchanged.
- Docs to update in Phase 9: wording "fixed one-stop" -> "fixed-rule baseline".

## Phase 7 — Performance Analytics (done, 2026-12-05)
- /performance/: runs the C benchmark harness (engine/src/bench) in a dedicated worker; 6 cases, quick/full modes, per-case re-run, median + IQR whiskers on a log axis (2 series, validated palette #257de0/#c81e2b, circle vs square markers), exact op counts, allocations, A÷B, answer-equality and leak checks, environment (timer resolution, cross-origin isolation), methodology, JSON download.
- Saved: reports/bench/2026-12-05/native-gcc-release.txt (full native run, Release build) and browser-quick-chrome.json (headless Chrome, quick mode). Honest finding: linear vs circular queue are within noise at these capacities (only ~96 compactions per 100k ops).
- Tests: 4 configurations pass (70 Unity cases + CLI); native vs WASM 120/120 identical.

## Phase 8 — Overview, explainers, responsive review (done, 2026-12-05)
- Overview (/): the hero is the live race (shared engine race; autoplays unless the reader prefers reduced motion) with the running order labelled as the doubly linked list; table of 7 families / 16 implementation variants (counts from DSA_SYLLABUS_MAPPING.md); page index.
- Explainers (Motion + SVG, driven by the engine's deterministic demo traces, with step controls, caption = trace message + C file/line, autoplay only when scrolled into view, reduced-motion = no autoplay and no tweening):
  1. "An overtake is six pointer writes" (dlist trace; pointers drawn per step; non-adjacent pointers arc; nodes slide only when the list is consistent again).
  2. "The next thing to happen is always at the root" (priority_queue trace; items keyed by insertion sequence so sifts show as swaps in tree and array).
- Remotion not used (licence question for team size unresolved); Motion/SVG instead, as decided in Phase 0.
- React Bits: evaluated, NOT used. Its effect components (text shimmer, particle backgrounds, animated counters, scroll fade-ins) are decorative; this product's motion carries data (cars on track, tower reordering, pointer rewiring, heap sifts), and the design rules reserve motion for that. Can be added on request.
- Responsive: scripts/responsive.mjs at 1440/1024/768/390 over 6 pages: 0 horizontal overflows after fixes (single-column grids used 1fr; parent grids with implicit columns; families table wrapper; long demo button labels). Screenshots in reports/responsive/2026-12-05/.

## Phase 9 — Documentation, offline, tests, deployment prep (2026-12-05)
- Docs: README.md; docs/BUILD.md, FACULTY_DEMO_GUIDE.md, VIVA_GUIDE.md, TROUBLESHOOTING.md, BENCHMARK_GUIDE.md, ACADEMIC_REPORT.md. Every command in them was run; claims were checked against the code (several corrections made while writing: events baseline is an unsorted array, outbox is a simple queue, SC/VSC/weather re-plan directly, equivalence = 3 circuits x 20 seeds x {gcc, clang}).
- Pending doc updates applied to SIMULATION_MODEL, ARCHITECTURE (as-built layout, timing via timespec_get), TESTING_PLAN, PRD.
- /docs/ page: 14 documents converted from Markdown at build time (scripts/build-docs.mjs, marked); /docs/<slug>/ static pages.
- Offline: scripts/generate-sw.mjs precaches the whole export (152 files). Defect found: Turbopack workers read their bootstrap config from the URL fragment, which a cached Response loses -> engine failed offline; fixed by re-wrapping worker responses. e2e/offline.mjs: all pages + link navigation pass offline.
- Deployment prep (NOT deployed): web/vercel.json (static export, COOP/COEP, wasm MIME, sw.js no-cache). public/pitiq.wasm is now committed; check-wasm.mjs fails the build unless the SHA-256 of every current engine/src/*.c is embedded in the binary (stale-binary test done).
- Tests added: Vitest (8: layout vs C, frame vs JSON on 3 circuits, Lab source vs compiled hashes, formatting); Playwright (12: every page + axe WCAG 2.1 AA serious/critical = none, faculty demo path, tower vs Lab order after the order has changed, BFS visits each vertex once, offline).
- Accessibility defects fixed (found by axe): code line numbers/comments contrast; pit-mark opacity; list with non-listitem child; timing-tower label/content mismatch; interactive nodes inside role=img; scrollable regions not focusable.
- CLI: strategy rows show circuit names and "B Nx slower" instead of "n=0" / "A/B 0.0x".
- Gitignore fix: generated sources.json had been committed because the pattern was not anchored to web/; now ignored and regenerated by prebuild/pretest.
- Results saved in reports/tests/2026-12-05/: 4 engine configs pass (70 Unity + CLI); equivalence 120/120; Vitest 8/8; Playwright 12/12; offline all pass.

## Independent review and fixes (2026-12-05, after Phase 9)
- Four independent reviewers: C memory safety and data structures; simulation and strategy; WASM boundary and frontend; documents and syllabus. Findings and dispositions: reports/review/2026-12-05/FINDINGS.md.
- All confirmed findings fixed. Regression tests added for every code fix, and those marked in FINDINGS.md were run against the old code to confirm that they fail there.
- Behaviour changes, recorded so that results can be compared:
  - retirements now use their own random stream, so races with retirements differ from before;
  - a queued pit stop re-checks the current plan;
  - the fixed baseline is rebuilt (Monza from the start: M-27 H-53).
  - The CLI golden file was regenerated: the only line that changed is the digest's log hash (a 15-lap instead of 17-lap safety car, and one car fitting softs instead of mediums, both from the stream change).
- Engine: 86 Unity cases; 4 configurations pass; equivalence 120/120. Web: Vitest 9/9; Playwright 13/13 (adds the redeploy test).
- Benchmarks re-run on the final engine: reports/bench/2026-12-05/native-gcc-release.txt (Release, gcc 13.3) and browser-quick-chrome.json.
- npm lockfile replaces the pnpm lockfile; a clean copy builds with `npm ci && npm run build`.
- vercel.json: framework null, static `out/`, `npm ci`.
- Not deployed. Not pushed.
