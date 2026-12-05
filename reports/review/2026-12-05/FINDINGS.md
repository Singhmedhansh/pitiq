# Independent review — findings and dispositions (2026-12-05)

Four reviewers that had not seen the work being written reviewed the project separately:
- memory safety and data-structure correctness (C);
- simulation, strategy search and determinism (C);
- the WebAssembly boundary and the web application;
- the accuracy of the documents and the syllabus coverage.

Each reported findings with reproductions. Every finding marked CONFIRMED was fixed. Each code fix has a regression test, and the tests marked † were run against the old code to show that they fail there.

## C: memory safety and data structures

| # | Finding | Severity | Disposition | Test |
|---|---|---|---|---|
| 1 | BFS/DFS heap overflow with parallel edges | High | `graph_list_add_edge` refuses duplicate edges | `test_graph_rejects_bad_edges_and_guards_bounds` † |
| 2 | `binary_heap_insert` overflow at capacity 0 (after destroy) | High | `grow` starts at 16; doubling guarded | `test_heap_after_destroy_and_bad_build` † |
| 3 | `binary_heap_build` accepted a negative count | Med-High | Refused | same † |
| 4 | `graph_reachable` read out of bounds for a bad target | Medium | Bounds check | `test_graph_rejects_bad_edges_and_guards_bounds` † |
| 5 | Division by zero: circular queue and hash tables with capacity 0 | Medium | Capacity checked at create and on use | `test_circular_queue_zero_capacity` †, `test_hash_tables_edge_cases` † |
| 6 | Open-addressing table grew without bound under insert/erase churn | Medium | Rebuild in place when the excess is tombstones | `test_hash_tables_edge_cases` † |
| 7 | Circular-list delete snapshot showed a node twice; crashed for one node | Medium | Size updated before the snapshot | `test_clist_delete_snapshot_matches_ring` † |
| 8 | Keys of 8+ characters were truncated but hashed and compared in full | Med-Low | Long keys refused | `test_hash_tables_edge_cases` † |
| 9 | DFS allocated O(V²) (88 MB for a 1,000-vertex path) | Med-Low | Stack sized E + 1 | `test_dfs_memory_is_linear_in_edges` † (20,000 vertices) |
| 10 | No check that `SearchResult` is large enough | Low | Checked | `test_graph_rejects_bad_edges_and_guards_bounds` |
| 11 | JSON writer looped forever after `json_destroy` | Low | Destroy marks the writer failed; growth starts at 256 | `test_json_writer_after_destroy` † |
| 12 | List and matrix disagreed on zero-length edges | Low | Zero and negative lengths refused | `test_graph_rejects_bad_edges_and_guards_bounds` |
| 13 | O(n) recursion depth in `bst_height` and others on a degenerate BST | Low | **Not changed.** Fails only past about 1,000,000 nodes (the project's maximum is 10,000); documented here | — |
| 14 | DList snapshot silently dropped nodes past 64 | Low | `truncated` flag in the JSON | `test_dlist_snapshot_reports_truncation` |
| 15 | Integer overflow when sizes pass about 2³⁰ | Low | Doubling guarded in heap and hash tables. **Not changed:** graph matrix and circular-queue indices, which are unreachable at project sizes | — |
| 16 | `clist_check` passed some corrupt rings | Low | Checks that `last` is reached exactly at step size − 1 | `test_clist_check_detects_wrong_size` |
| 17 | Level-order complexity comment said O(width) | Doc | Corrected to O(n) | — |

## C: simulation and strategy

| # | Finding | Severity | Disposition | Test |
|---|---|---|---|---|
| 1 | A queued pit stop ran against a plan replaced in the same instant (167 off-plan stops in 900 races) | High | The stop re-checks the plan in force | `test_queued_pit_stop_obeys_the_current_plan` † |
| 2 | `strategy_evaluate_plan` read past the fuel array for end laps beyond the finish | Medium | Laps validated before any lookup | `test_evaluate_rejects_out_of_range_laps` |
| 3 | The fixed baseline was often illegal mid-race and near the finish | Medium | Rebuilt on the evaluator's rules (fewest stops; equal fresh stints of at least 5 laps). Legal whenever any legal plan exists, for every state on the three real circuits | `test_fixed_baseline_legal_whenever_a_legal_plan_exists` |
| 4 | Retirements shared the incident random stream | Low-Med | Retirements get their own stream | `test_retirements_do_not_move_incidents` † |
| 5 | `race_set_plan` did no legality check | Low | Plans must evaluate as legal | `test_set_plan_refuses_illegal_plans` † |
| 6 | The search could report "budget-limited" when it had in fact finished | Low | **Not changed.** It errs on the cautious side and never falsely claims "exhaustive" | — |
| 7 | Equal-time results were ranked by heap slot | Low | Ranked by discovery order | — |
| 8 | `strategy_search_step(…, 0)` made no progress | Low | Clamped to at least 1 node | `test_step_zero_progresses_and_ties_follow_discovery` |
| — | Statements in the documents contradicted by the code | Doc | All corrected (SIMULATION_MODEL.md, ACADEMIC_REPORT.md) | — |

## Web and WebAssembly boundary

| # | Finding | Severity | Disposition | Test |
|---|---|---|---|---|
| 1 | The strategy worker rebuilt the race without the user's interventions | High | Interventions recorded with their event count and clock, and replayed (`replay.js`) | `tests/unit/replay.test.ts` (also shows the old way differs) |
| 2 | A service-worker update broke tabs that were already open | High | The new worker waits; a "Reload" notice is offered; old caches are deleted only after takeover | `e2e/sw-update.spec.ts` |
| 3 | The pit call stayed on "Searching…" (every frame cancelled the search) | Medium | The effect depends on the key, not the frame; request counter | — (manual check; timing-dependent) |
| 4 | Strategy Lab showed one car's plans under another car's name | Medium | Results tagged with their car; superseded runs ignored | — |
| 5 | The service worker cached error pages over good ones | Medium | Only `ok` same-origin responses are cached | — |
| 6 | Lab capture could wait forever | Medium | Stops on finish, structure change, Cancel or 2-minute timeout; disarms the engine | — |
| 7 | `api_race_arm_trace` left the old structure attached | Med (engine) | `race_detach_traces` before every arm | Reviewer's scenario re-run (arm heap, then standings): only `dlist.c` steps captured |
| 8 | `check-wasm` ignored header and API changes | Medium | Fingerprint over every header and the API file | Manual test: a header edit now fails the build |
| 9–11 | Null race handles; trapped engine kept answering; calls to a dead worker hung | Low | Guards, a trapped flag, a `dead` client, workers recreated | — |
| 12 | Out-of-memory fallback JSON reported the wrong length | Low | Fixed length | — |
| 13 | The Performance run continued after leaving the page | Low | Cancelled on unmount; errors caught | — |
| 14 | Circuits could search from the previous circuit's start vertex | Low | Start vertex validated; stale responses ignored | — |
| 15 | An outdated plan could be applied | Low | Covered by the legality check in `race_set_plan` | C test above |
| 16 | `vercel.json` framework preset with `outputDirectory` | Low | `framework: null`: the static `out/` is deployed as built | — |
| 16 | Raw worker `.ts` files copied into the build; `crypto.subtle` unavailable on plain-http LAN addresses | Low | **Not changed** (harmless; documented) | — |

## Documents and syllabus

- **`npm ci` failed (there was no `package-lock.json`).** Switched to an npm lockfile with versions identical to those installed. A clean copy of the repository now passes `npm ci && npm run build`.
- **Factual errors corrected:**
  - probabilities are per 10,000, not per 2³²;
  - reachability is shown with each search, not checked at load;
  - the benchmark's BST data runs nearly sorted, getting faster, not slower;
  - the N-ary tree is used for display and traversal, while the search walks the tree implicitly;
  - `simple_queue.c` does not compact;
  - the brute-force check has a narrower scope than stated;
  - rain does not cause tyre changes;
  - CLI commands in the syllabus mapping corrected;
  - unit numbering made consistent;
  - file and line counts corrected;
  - overclaims removed ("every decision", "line by line").
- **Syllabus topics not covered** are listed honestly in ACADEMIC_REPORT.md §7 and were not added. Infix to postfix conversion and postfix evaluation is the most likely viva topic.
