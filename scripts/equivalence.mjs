// equivalence.mjs — native C vs WebAssembly determinism test (SIM-9).
// For every seed and circuit, runs the full race natively (CLI built with gcc
// and with clang) and in WebAssembly (Node), and compares the complete event
// log JSON byte for byte plus the digest (event count, hash, clock, order).
// Usage: node scripts/equivalence.mjs [--seeds N] [--out file.json]
import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { loadEngine } from '../web/src/engine/wasm-loader.js';

const args = process.argv.slice(2);
const seeds = Number(args[args.indexOf('--seeds') + 1] || 20);
const outFile = args.includes('--out') ? args[args.indexOf('--out') + 1] : null;
const circuits = ['monza', 'silverstone', 'monaco'];
const natives = [['gcc', 'build/pitiq'], ['clang', 'build-clang/pitiq']];
const engine = await loadEngine(readFileSync('web/public/pitiq.wasm'));
const e = engine.exports;

let compared = 0, identical = 0;
const failures = [];
for (let c = 0; c < circuits.length; c++) {
  for (let s = 1; s <= seeds; s++) {
    const seed = s * 1013;
    const race = e.api_race_create(seed, c, 0, 22, 7, 2);
    e.api_race_run_to_finish(race);
    const state = engine.json(e.api_race_state_json(race));
    const wasmLog = engine.text(e.api_race_log_json(race, 0, 1e9));
    const wasmDigest = { seed, circuit: c, events: state.eventsProcessed, logCount: state.logCount,
      logHash: state.logHash, clockUs: state.clockUs,
      order: state.order.filter(d => d.status !== 'retired').map(d => d.code) };
    e.api_race_destroy(race);
    for (const [compiler, binary] of natives) {
      const output = execFileSync(binary, ['--seed', String(seed), '--circuit', circuits[c], 'race end; digest; dump-log'],
        { encoding: 'utf8', maxBuffer: 64 << 20 });
      const lines = output.split('\n');
      const digestLine = lines.find(l => l.startsWith('{"seed"'));
      const logLine = lines.find(l => l.startsWith('[{"index"'));
      const nativeDigest = JSON.parse(digestLine);
      compared++;
      const same = JSON.stringify(nativeDigest) === JSON.stringify(wasmDigest) && logLine === wasmLog;
      if (same) identical++;
      else failures.push({ compiler, seed, circuit: circuits[c], nativeDigest, wasmDigest });
    }
  }
}
const summary = { seeds, circuits, comparisons: compared, identical, failures: failures.length,
  liveAllocationsAfter: e.api_live_allocations(),
  liveAllocationsNote: 'expected 1: the engine-owned JSON result buffer, created on first use and reused (not a leak)', firstFailure: failures[0] ?? null };
console.log(JSON.stringify(summary, null, 2));
if (outFile) writeFileSync(outFile, JSON.stringify(summary, null, 2));
process.exit(failures.length === 0 ? 0 : 1);
