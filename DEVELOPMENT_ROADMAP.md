# PitIQ — Development Roadmap (revision 2)

Effort is in focused working sessions (one session ≈ one long build turn plus your review). Exit criteria are checked by running things and saving the output.

## MVP cut-line

| Mandatory (MVP) | Optional |
|---|---|
| All 16 C implementation variants + algorithms + ADTs + allocators, tested under sanitizers | B-tree, trie, splay tree |
| Race engine R1–R11 (integer model) | Inter/wet compounds |
| Strategy engine S1–S9 | DP and greedy baselines |
| **Native CLI C1–C9** | Coloured / curses CLI interface |
| 7 web pages, offline-capable | Three.js 3D circuit |
| 3 circuits | More circuits, editor |
| 2 explainers (linked-list overtake, heap events) | Remaining 3 explainers; MP4 export |
| Static deploy on Vercel | Custom domain |

## Phases

| Phase | Deliverable | Exit criteria (run and saved) | Sessions |
|---|---|---|---|
| 0 | Planning set rev 2 + pure-C17 toolchain validation | **Done**: native gcc/clang, Unity under ASan/UBSan, WASM in Node and Chrome, byte-identical outputs, independent reference match. Awaiting your review | ✔ |
| 1 | `engine/` core and DSA library: memory, fixed pool, PCG32, counters, traces, JSON writer, all 16 variants, algorithms, ADTs; CMake; Unity suite | All tests pass on gcc and clang, with and without sanitizers; allocation-failure sweeps pass; reference comparisons pass | 3 |
| 2 | Integer models and lookup tables, circuits, discrete-event engine; **CLI: race, standings, pits, events, inspect**; WASM build + equivalence script | SIM-1…10 pass; CLI-1…3 pass for these commands; 53-lap 20-car race < 50 ms in WASM | 2–3 |
| 3 | Strategy tree, stack DFS, branch-and-bound, bounded max-heap top-K, resumable batches, recompute hooks; **CLI: strategy, bench** | STR-1…6 pass; first result < 300 ms in WASM | 2 |
| 4 | Next.js shell, tokens, Archivo/JetBrains Mono, components, two-worker engine client, service worker skeleton | Component sheet screenshot reviewed; layout-offset test passes; keyboard and reduced-motion checks | 1–2 |
| 5 | Race Control, Strategy Lab | Demo path steps 1–3 pass in Playwright; race stays ≥ 50 fps during search | 2 |
| 6 | DSA Lab (all variants, step-through, C source with hash check), Circuit Explorer | Visualisation-accuracy tests pass for every structure | 3 |
| 7 | Performance page + browser benchmark harness (matching CLI `bench`) | Six comparisons run live; op counts stable; timer status shown | 1 |
| 8 | Explainers (Remotion if licence confirmed, otherwise Motion/SVG), Overview hero, polish, accessibility, responsive | Axe clean; four breakpoints reviewed | 2 |
| 9 | Docs page, offline test, full e2e; **screenshots of every page for your approval (G1)**; **Vercel deploy after approval (G2)** | Full suite green; you approve screenshots; deployed preview passes demo path; offline reload works | 1–2 |

**Total: about 17–21 sessions.** The CLI arrives in Phases 2–3, so a complete, demonstrable C project exists by about session 8 even before the web UI. If time runs short, Phases 1–3 (engine + CLI) + Race Control + DSA Lab are the core, at about session 12.

## Risk burn-down

1. C toolchain native + WASM — **done** (Phase 0 rev 2, `spikes/c17-toolchain/results/`).
2. Screenshot tooling — **done** (system Chrome works under Playwright).
3. Fixed-point fidelity — lookup tables and rounding helper tested in Phase 2 week one.
4. Strategy search size — node counts measured on day one of Phase 3.
5. Benchmark timer resolution — cross-origin isolation and batched samples in Phase 7.
6. Remotion licence — decide before Phase 8 (needs team size / institution answer).

## Deployment (Phase 9, after G1 and G2)

- `next build` with `output: 'export'` → `out/` with `pitiq.wasm` and `sw.js`; `vercel.json` sets COOP/COEP headers and the `application/wasm` type.
- New Vercel project on your account via the connected Vercel integration (Hobby, ₹0). Preview first; production only after you confirm the preview.
- Local git repository from Phase 1. Nothing pushed to GitHub unless you say so.

## Definition of done

All MVP rows complete; all tests in TESTING_PLAN.md run green with saved output; CLI fallback demonstrated; benchmarks measured live; you have approved screenshots of every page; the deployed site runs the demo path and reloads offline.
