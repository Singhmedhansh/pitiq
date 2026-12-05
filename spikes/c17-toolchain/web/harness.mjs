// harness.mjs — runs in Node and in the browser. Generates the same input
// as cli.c (PCG32 re-implemented with BigInt), copies it into WASM memory,
// calls the exported C function and reads the result struct back.
const MASK64 = (1n << 64n) - 1n;
class Pcg32 {
  constructor(seed, stream) {
    this.state = 0n; this.inc = ((stream << 1n) | 1n) & MASK64;
    this.next(); this.state = (this.state + seed) & MASK64; this.next();
  }
  next() {
    const old = this.state;
    this.state = (old * 6364136223846793005n + this.inc) & MASK64;
    const xorshifted = Number((((old >> 18n) ^ old) >> 27n) & 0xffffffffn) >>> 0;
    const rot = Number(old >> 59n);
    return ((xorshifted >>> rot) | (xorshifted << ((32 - rot) & 31))) >>> 0;
  }
  below(bound) {
    const threshold = ((2 ** 32 - bound) >>> 0) % bound;
    for (;;) { const r = this.next(); if (r >= threshold) return r % bound; }
  }
}

export async function runSpike(wasmBytes) {
  const { instance } = await WebAssembly.instantiate(wasmBytes, {});
  const e = instance.exports;
  e._initialize();
  const count = 1000, seed = 2026n;
  const rng = new Pcg32(seed, 99n);
  const values = new Int32Array(count);
  for (let i = 0; i < count; i++) values[i] = rng.below(100000);

  const inputPtr = e.api_alloc(count * 4);                        // C malloc, called from JS
  new Int32Array(e.memory.buffer, inputPtr, count).set(values);   // JS -> WASM
  const resultPtr = e.api_run(inputPtr, count, Number(seed & 0xffffffffn), Number(seed >> 32n));
  const view = new DataView(e.memory.buffer, resultPtr, e.api_result_size()); // WASM -> JS
  const result = {
    list_size: view.getInt32(0, true),
    list_sum: Number(view.getBigInt64(8, true)),
    list_checksum: view.getUint32(16, true),
    race_time_ms: Number(view.getBigInt64(24, true)),
    rng_first: view.getUint32(32, true),
    allocations_total: view.getInt32(36, true),
    allocations_live_after_cleanup: view.getInt32(40, true),
    ok: view.getInt32(44, true),
  };
  e.api_free(inputPtr);
  return result;
}
