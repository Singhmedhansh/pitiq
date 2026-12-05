# PitIQ — Skills, Plugins and Tools (revision 2)

"Will use" means installed and planned for the named phase. Nothing is claimed as used before it has been.

## 1. Engine toolchain (pure C17 — verified by running it on 2026-12-05)

| Tool | Version | Status | Used for |
|---|---|---|---|
| gcc | 13.3 | **Validated** — `-std=c17` with strict warnings as errors | Native CLI, tests, sanitizers |
| clang | 18.1 | **Validated** — native and `--target=wasm32-wasip1` | Second native compiler; WebAssembly |
| WASI SDK 25 sysroot + builtins | from GitHub releases | **Validated** — 51,787-byte module, zero imports, C ABI exports | C standard library (`malloc`/`free`) for WASM |
| CMake | 3.28 | Available | `engine/CMakeLists.txt` (Phase 1) |
| Unity test framework | 2.6.1 (MIT) | **Validated** — 8/8 tests under ASan + UBSan | C unit tests |
| AddressSanitizer / UBSan / LeakSanitizer | gcc 13, clang 18 | **Validated** | Memory safety |
| Python 3.13 | — | Used for the independent reference check | Test references, lookup-table generator |
| Emscripten | — | Not reachable here; not needed | — |
| C++ compiler | — | **Not used by any build** | — |

Evidence: `spikes/c17-toolchain/results/README.md`.

## 2. Web toolchain

| Tool | Status | Used for |
|---|---|---|
| Node 22, pnpm 10 | Available | Web app, scripts |
| Google Chrome (system) + Playwright library | **Validated** — ran the WASM module headless | E2E tests, screenshots |
| Playwright's own browser downloads | Blocked here | Firefox/WebKit runs need a machine that can download them |
| Vercel CLI | Installable from npm (68.6.0) | Optional; deploy via the connected Vercel integration |

## 3. Skills that will be used

| Skill | Phase | Purpose |
|---|---|---|
| frontend-design | 0 (used), 4–8 | Visual direction and critique |
| ui-consistency (finding-patterns → planning → implementing → verifying) | 4–8 | Consistent tokens and conventions across pages |
| dataviz | 4, 7 | Team palette validation; telemetry and benchmark charts |
| fonthound | 4 | Confirm and load Archivo / JetBrains Mono |
| remotion (best-practices, create, interactivity, studio, docs) | 8 | Explainers, if licence confirmed |
| design: accessibility-review, design-critique | 8 | WCAG AA review; screenshot critique before G1 |
| ux-agent-skills: usability-audit | 9 | Heuristic audit before deploy |
| securitymaxxing: ship-check | 9 | Pre-deploy check (headers, CSP with `wasm-unsafe-eval`, service worker scope) |
| anthropic-skills: docs | if asked | Exporting documentation as Word/PDF |

No installed skill is specific to C programming or WebAssembly. Engine quality is instead enforced by the toolchain itself: strict warnings, two compilers, sanitizers, allocation-failure sweeps, independent reference checks and native ↔ WASM equivalence.

## 4. Connected tools (MCP)

| Server | Phase | Purpose |
|---|---|---|
| Vercel | 9 | Project, preview and production deploy, build logs — **only after G2** |
| Front-End Checklist | 8–9 | Performance and accessibility rule checks |
| UX Patterns | 5–6 | Step controllers, dense tables |
| Rams | 8 | Design review of rendered UI code |
| Mermaid Chart | 9 | Architecture diagrams for the Docs page |
| Mobbin | 4 | Reference screens for dense data UIs (inspiration only) |

Connected but not relevant (unused, keeps cost at zero): Canva, ElevenLabs, Krea, PayPal, PostHog, Razorpay, Render, Supabase, LogRocket.

## 5. Libraries (all free)

| Library | Licence | Why |
|---|---|---|
| Unity | MIT | C unit tests (vendored) |
| Next.js 15, React 19, TypeScript | MIT / Apache-2.0 | Required stack |
| Motion (`motion/react`) | MIT | Interaction animation |
| React Bits | MIT + Commons Clause (to confirm per component) | 2–3 components at most, restyled to tokens |
| `remotion`, `@remotion/player` | Remotion licence | See below |
| d3-scale, d3-shape | ISC | Chart maths |
| Vitest, Playwright, axe-core | MIT / Apache-2.0 / MPL-2.0 | Tests |
| Archivo, JetBrains Mono | OFL | Fonts, self-hosted |

**Remotion licence:** free for individuals and teams of up to 3 people; educational institutions need written permission from Remotion. Needs your answer on team size and whether the work counts as an RVCE work. Fallback with identical content: Motion-driven SVG explainers.

## 6. Recommended additions (not installed)

| Tool | Why | How |
|---|---|---|
| Context7 MCP (free) | Current API docs for Next.js 15, Motion, Remotion | Add the Context7 connector in Claude settings |
| Playwright MCP | Interactive browser driving during UI review | `claude mcp add playwright npx @playwright/mcp@latest` (Claude Code) |
| Allow `cdn.playwright.dev` | Firefox and WebKit test runs | Claude settings → Capabilities → allowed domains |
| `clang-format` | One-command consistent indentation for the C code | usually bundled with clang on your laptop; a `.clang-format` file will be committed |
