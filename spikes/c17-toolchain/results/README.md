# Pure-C17 toolchain validation — results

Run `./validate.sh` from `spikes/c17-toolchain/` to reproduce. Every file here is the saved output of that run.

| Check | Evidence | Result |
|---|---|---|
| Native compilation, C17, strict warnings as errors (gcc 13, clang 18) | 01-build.txt | Pass |
| No C++ compiler used | 01-build.txt (grep of build script) | Pass |
| Dynamic memory (malloc/free through counted wrappers) | 03-*.json `allocations_total` 1000, `allocations_live_after_cleanup` 0 | Pass |
| Custom singly linked list, Unity tests incl. allocation-failure injection and repeated reset, under ASan + UBSan | 02-unit-tests-asan-ubsan.txt | 8/8 pass, no sanitizer reports |
| WebAssembly compilation (clang --target=wasm32-wasip1, WASI SDK 25 sysroot) | 06-wasm-module.txt | 51,787 bytes, **zero imports** |
| C ABI exports | 06-wasm-module.txt | api_alloc, api_free, api_run, api_result_size |
| JavaScript → WASM data exchange | web/harness.mjs writes 1000 int32 into memory from api_alloc | Pass |
| WASM → JavaScript data exchange | harness reads the 48-byte result struct with DataView; layout pinned by _Static_assert | Pass |
| Execution in Node | 04-wasm-node.json | Pass |
| Execution in a browser (headless Google Chrome 158) | 05-wasm-chrome.json, 05-wasm-chrome.png, 05-wasm-chrome-log.txt (no page errors) | Pass |
| Native ↔ WASM consistency (same seed, same input) | 07-consistency.txt | gcc = clang = Node WASM = Chrome WASM, byte-identical |
| Correctness against an independent Python reference | 08-independent-reference.txt | 5/5 values match |

Scope note: this spike proves the toolchain with integer arithmetic. Floating-point is deliberately not relied on; the engine plan uses integer/fixed-point timing (see SIMULATION_MODEL.md §8).
