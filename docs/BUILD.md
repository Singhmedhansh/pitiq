# Building PitIQ

There are three builds. All of them compile the same C files in `engine/src/`.

| Build | Produces | Needs |
|---|---|---|
| Native | `pitiq` command-line program, test binaries | A C17 compiler (gcc ≥ 11 or clang ≥ 14), CMake ≥ 3.20 (optional) |
| WebAssembly | `web/public/pitiq.wasm` | clang ≥ 16 with the wasm32 target, WASI SDK 25 sysroot and builtins |
| Web | `web/out/` static site | Node 22, npm |

Verified on this project's machine with gcc 13.3, clang 18.1.3, WASI SDK 25 and Node 22.23.

---

## 1. Native build

### With CMake

```sh
cmake -S engine -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/pitiq                     # interactive
ctest --test-dir build            # 9 Unity test programs + CLI golden tests
```

The compiler flags are strict and treat every warning as an error: `-std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Werror`. Choose the compiler with `-DCMAKE_C_COMPILER=clang`.

### Without CMake (one line)

```sh
gcc -std=c17 -O2 -Iengine/include -Iengine/generated $(find engine/src -name '*.c') engine/cli/*.c -lm -o pitiq
```

On Windows without a shell, install MSYS2 or WSL and use the same line. The engine uses only ISO C17 (`timespec_get` for timing) and has no POSIX dependency.

### Sanitizers

```sh
cmake -S engine -B build-asan -DPITIQ_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan && ctest --test-dir build-asan --output-on-failure
```

This enables AddressSanitizer (which includes leak detection) and UndefinedBehaviorSanitizer. With clang on Ubuntu, the sanitizer runtime is a separate package: `sudo apt-get install libclang-rt-18-dev`.

### Everything at once

```sh
sh scripts/run-engine-tests.sh
```

This builds and runs all tests four ways: gcc, clang, gcc with sanitizers, and clang with sanitizers. Logs are saved in `reports/tests/<date>/`, and the script exits non-zero if any run fails.

### Using the CLI

```
pitiq> help
pitiq> race laps 10; standings          # several commands separated by ';'
pitiq> events heap                      # the pending-event binary heap, drawn as a tree
pitiq> pits VER                         # a driver's pit history (singly linked list)
pitiq> strategy VER top 5 budget 200000 # tree search from the current race state
pitiq> inspect avl | inspect bfs 0 | inspect matrix
pitiq> sc ; vsc ; rain ; retire CAS     # race-control demonstrations
pitiq> bench quick                      # measured benchmarks
pitiq> digest                           # hash of the race state (determinism checks)
```

The program also reads commands from standard input, so you can script it: `printf 'race end\nstandings\n' | ./build/pitiq`.

---

## 2. WebAssembly build

```sh
sh scripts/build-wasm.sh
```

The script does three things:

1. Runs `scripts/gen_source_hashes.py`, which writes the SHA-256 of every `.c` file into `engine/generated/source_hashes.h`.
2. Compiles all engine sources and `engine/api/pitiq_api.c` with `clang --target=wasm32-wasip1 -mexec-model=reactor -O2`, with the same warnings as the native build.
3. Copies the result to `web/public/pitiq.wasm` and prints its size, imports and export count.

It looks for the WASI SDK at `~/toolchain/wasi-sysroot-25.0` and `~/toolchain/libclang_rt.builtins-wasm32-wasi-25.0/`. Override these with `WASI_SYSROOT` and `WASI_BUILTINS`. Download both from the WASI SDK release page on GitHub; they are free and need no installation.

The engine is plain C, so neither Emscripten nor a C++ compiler is used. The module imports only four WASI functions (clock, write, seek and close). The browser supplies these through a small shim in `web/src/engine/wasm.ts`.

### Checking native and WASM agree

```sh
cmake --build build && node scripts/equivalence.mjs
```

This runs a full race for 3 circuits × 20 seeds in WebAssembly (under Node). It runs the same races natively with both the gcc and the clang builds, then compares the complete event log byte for byte, plus a digest of the final state (event count, log hash, clock and finishing order). That makes 120 comparisons, and the last run gave 120/120 identical. The clang binary is expected at `build-clang/pitiq`.

### Why the `.wasm` file is committed

Hosting services have no WASI SDK, so `web/public/pitiq.wasm` is kept in git. A stale binary cannot slip through, because `npm run build` first runs `web/scripts/check-wasm.mjs`. That script computes the SHA-256 of every current `.c` file in `engine/src/`, and one fingerprint over every header and `engine/api/pitiq_api.c`, and fails the build if any of them is missing from the binary. After any engine change, run `scripts/build-wasm.sh`.

---

## 3. Web build

```sh
cd web
npm ci                 # exact versions from package-lock.json
npm run build          # checks the WASM, extracts C source regions, builds, writes the service worker
npm run serve          # http://localhost:4173 with the same headers as production
```

`npm run dev` starts a development server, but the service worker is only registered in a production build.

What `npm run build` does:
1. **`prebuild`**:
   - `extract-source-regions.mjs` copies the marked C functions (`/* @lab:begin name */ … /* @lab:end */`) into `src/lab/generated/sources.json` for the code panels;
   - `build-docs.mjs` converts the Markdown documents into `src/docs/generated/docs.json` for the Documentation page;
   - `check-wasm.mjs` runs the source check described above.
2. **`next build`** writes a static export (`output: 'export'`) to `out/`.
3. **`generate-sw.mjs`** writes `out/sw.js`, which precaches every file of the build.

### Tests

```sh
npm test                      # Vitest unit tests (layout offsets, source hashes, replay, formatting)
npm run e2e                   # builds, then Playwright: pages, accessibility (axe), demo path, offline, redeploy
node e2e/offline.mjs          # offline check on its own (needs `npm run serve` running)
```

Playwright uses the Chrome found at `/usr/bin/google-chrome`. Set `CHROME_PATH` to use another one.

### Headers

Precise benchmark timers need cross-origin isolation, so `npm run serve` and `vercel.json` both send:

```
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

Without these the site still works. The Performance page will show "Cross-origin isolated: No", and the browser's timer will be coarser.

---

## 4. Deploying (prepared, not done)

`web/vercel.json` sets the build command, the output directory (`out`) and the headers. To deploy, import the repository in Vercel with **Root Directory = `web`**. No environment variables or paid features are needed. Any static host works if it can send the two headers above and serve `.wasm` as `application/wasm`.
