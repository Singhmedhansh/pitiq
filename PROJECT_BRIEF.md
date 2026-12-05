# PitIQ — Project Brief (revision 2)

**An intelligent Formula 1 race strategy simulator built on hand-written data structures and algorithms in C.**

| | |
|---|---|
| Course | Data Structures and Algorithms — Project Based Learning |
| Programme | B.E. Computer Science and Engineering (AI & ML), III semester |
| Institution | RV College of Engineering, Bengaluru |
| Status | Phase 0 revision 2 — awaiting review of corrections |
| Last updated | 2026-12-05 |

## Revision history

| Rev | Date | Change |
|---|---|---|
| 1 | 2026-12-05 | Initial planning set (C++17 engine) |
| 2 | 2026-12-05 | Faculty requirement: engine rewritten as ISO C17. Native CLI added. Bounded max-heap top-K, search-result labelling, integer timing, service worker, benchmark honesty, separate strategy worker, ownership documentation. Pure-C toolchain re-validated |

## 1. Problem statement

A Formula 1 race is decided as much on the pit wall as on the track. Teams must decide, under uncertainty and in real time, when to stop, which tyre compound to fit and how to react to safety cars, weather and traffic. Each decision trades tyre degradation, fuel load, track position and pit-lane time against each other, and the number of possible strategies grows exponentially with race length.

PitIQ models this as a discrete-event simulation and a bounded search over a strategy decision tree. All of the decision-making is custom data structures and algorithms from the DSA syllabus, written in ISO C17. The same C code runs as a native command-line program and, compiled to WebAssembly, inside a web application. No large language model or external AI service makes any decision.

## 2. Objectives

1. Implement every structure in Units I–V from scratch in C (7 families, 16 implementation variants, plus the required algorithms), each with its own tests and a real job in the simulator.
2. Write the C so a third-semester student can explain any function in a viva: plain structs and functions, explicit pointer updates, documented complexity and ownership.
3. Simulate a full race reproducibly with tyre degradation, fuel, traffic, overtaking, pit stops, safety cars, weather and retirements, using a documented integer model.
4. Recommend pit strategies with an N-ary tree, stack-based backtracking and branch-and-bound, and say plainly what kind of result it is.
5. Let faculty watch each structure work on live state, step by step, next to the C source that runs it.
6. Measure, never assume, the performance of naïve versus efficient structures.
7. Provide a native CLI that demonstrates everything without a browser or network.

## 3. Scope

| Mandatory (MVP) | Optional |
|---|---|
| All syllabus structures + algorithms, tested under sanitizers | B-tree, trie, splay tree |
| C17 engine → native CLI and WebAssembly | DP and greedy strategy baselines |
| 3 circuits, 22-car 2026 F1 grid | Inter/wet tyres |
| Full race feature set | Three.js 3D circuit |
| Strategy engine with labelled results | MP4 export of explainers |
| 7 web pages + CLI | More circuits |
| 2 explainer animations (5 in the final build, Remotion licence permitting) | Custom domain |

## 4. Honesty constraints

- PitIQ is a model. All parameters are documented assumptions; the UI labels simulated values as simulated.
- Driver and team identities follow the 2026 grid; performance is simulated; circuits are simplified approximate traces of real venues.
- Strategy results are labelled "Exhaustive within constraints" or "Budget-limited — best found", never "optimal".
- Benchmarks are measured at run time; timer limits are shown.
- Tests are reported only after they have run, with saved output.

## 5. Deliverables

C engine and CLI, web application, tests and saved results, benchmarks, integrated academic documentation, explainer animations, and the planning set: PROJECT_BRIEF, PRD, ARCHITECTURE, DSA_SYLLABUS_MAPPING, SIMULATION_MODEL, DESIGN_SYSTEM, TESTING_PLAN, DEVELOPMENT_ROADMAP, SKILLS_AND_PLUGINS.

## 6. Approval gates

| Gate | Approves | Before |
|---|---|---|
| G0 | Architecture, UI direction, roadmap — **conditionally approved; revision 2 under review** | Phase 1 |
| G1 | Screenshots of every page | Deployment |
| G2 | Vercel project and deployment | First public deploy |

Nothing is pushed to GitHub, deployed publicly or paid for without explicit approval.
