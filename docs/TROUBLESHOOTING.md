# Troubleshooting

## Web application

**The page says "Engine unavailable", or the race never starts.**
The WebAssembly engine failed to load.
- Make sure you are serving the built site with `npm run serve` (or any static server), not opening `out/index.html` as a file. Browsers block workers and WebAssembly on `file://` URLs.
- Check that `web/public/pitiq.wasm` exists and that the server sends it as `application/wasm`. `npm run serve` does both.
- Open the browser console. A message about `WebAssembly.instantiate` usually means an old or partial `.wasm` file. Rebuild it with `sh scripts/build-wasm.sh`, then `npm run build`.

**`npm run build` fails with "pitiq.wasm was not built from the current C sources".**
This is intended. A C file changed after the WASM was built, so the site would show C code that is not the code running. Run `sh scripts/build-wasm.sh` from the repository root, then build again.

**`npm run build` fails with "public/pitiq.wasm is missing".**
Run `sh scripts/build-wasm.sh` (it needs the WASI SDK; see BUILD.md §2). Or restore the committed file with `git checkout web/public/pitiq.wasm`.

**The DSA Laboratory shows "Source differs from the engine".**
The extracted C source and the compiled engine come from different versions. Run `npm run build` again, which re-extracts the source. If that doesn't fix it, rebuild the WASM first.

**The Performance page says "Cross-origin isolated: No".**
The site still works, but the browser's timer is coarser. Benchmarks remain valid, because every sample is long, but the IQR may be wider. Serve with `npm run serve` or deploy with `vercel.json`, which both send `Cross-Origin-Opener-Policy` and `Cross-Origin-Embedder-Policy`.

**Benchmark numbers vary between runs.**
That is expected on a shared machine. Close other tabs, plug in the laptop, and use **Full** mode, which takes more samples. Compare A with B within one run, not runs with each other. The operation counts never vary; if they do, it is a bug.

**The site doesn't work offline.**
It must be opened once while online, after a production build (`npm run build`, not `npm run dev`). Then wait a few seconds for the service worker to finish caching. To check, open DevTools → Application → Service Workers: it should show `sw.js` as activated. Run `node e2e/offline.mjs` to test it automatically.

**After rebuilding, the browser still shows the old version.**
The service worker serves the cached build until the new one is installed. Reload twice, or in DevTools → Application choose "Update on reload".

**The race looks frozen.**
- It may be paused: press **Play**.
- It may have finished: use **Restart this race** or **Start new race**.
- Hidden browser tabs slow down timers. Bring the tab to the front.

## Native build

**`error: implicit declaration` or warnings treated as errors.**
The build uses `-Werror` on purpose. Use gcc ≥ 11 or clang ≥ 14 with `-std=c17`. Older compilers may lack C17 or warn differently.

**Sanitizer build fails to link with clang (`libclang_rt.asan` not found).**
Install the runtime: `sudo apt-get install libclang-rt-18-dev`, matching your clang version.

**`ctest` reports the CLI test failing after an engine change.**
The CLI test compares a scripted session with `engine/tests/cli/golden_session.txt`. If you changed behaviour on purpose, look at the diff the test prints. Only if every difference is intended, regenerate the file:
```sh
UPDATE_GOLDEN=1 sh engine/tests/cli/run_cli_tests.sh build/pitiq engine
```
Record why in DEVELOPMENT_STATUS.md. Never regenerate a golden file just to make a test pass.

**`node scripts/equivalence.mjs` reports differences.**
Native and WASM builds disagree, which breaks determinism and is a real bug. Typical causes:
- floating point creeping into the engine;
- reading uninitialised memory (run the sanitizer build);
- different integer widths (use the `<stdint.h>` types);
- iterating a hash table in an order that depends on addresses.

**Windows.**
Use WSL or MSYS2 and the one-line gcc build in BUILD.md. The engine and the CLI use only standard C17 headers, with no POSIX or Windows API.

## During a viva or demo

- If the browser misbehaves, reload. The seed is kept, so the race replays identically.
- If the network fails, the site still works offline once it has been opened.
- If the browser can't be used at all, switch to `./build/pitiq`. Same engine, same seed, same numbers.
