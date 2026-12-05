import { readFileSync } from 'node:fs';
import { loadEngine } from '../../src/engine/wasm-loader.js';

/** Loads the committed public/pitiq.wasm in Node, exactly as the workers do in the browser. */
export async function engine() {
  return loadEngine(readFileSync(new URL('../../public/pitiq.wasm', import.meta.url)));
}
