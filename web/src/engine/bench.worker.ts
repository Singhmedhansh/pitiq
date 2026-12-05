/// <reference lib="webworker" />
// Benchmark worker: runs the C benchmark harness (engine/src/bench) inside
// WebAssembly. Timing uses the browser's clock through the WASI shim, so its
// resolution is whatever this browser allows; the page reports it.
import { serve } from './rpc';
import { getEngine, type Engine } from './wasm';

let engine: Engine;

serve({
  async init() {
    engine = await getEngine();
    return {
      timerResolutionNs: engine.exports.api_timer_resolution_ns(),
      crossOriginIsolated: (self as unknown as { crossOriginIsolated?: boolean }).crossOriginIsolated ?? false,
      hardwareConcurrency: navigator.hardwareConcurrency,
      userAgent: navigator.userAgent,
    };
  },
  describe(quick: boolean) { return engine.json(engine.exports.api_bench_describe_json(quick ? 1 : 0)); },
  run(caseIndex: number, sizeIndex: number, samples: number, warmups: number, minSampleMs: number, quick: boolean) {
    return engine.json(engine.exports.api_bench_run_json(caseIndex, sizeIndex, samples, warmups, minSampleMs, quick ? 1 : 0));
  },
});
