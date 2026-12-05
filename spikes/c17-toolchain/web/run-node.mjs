import { readFileSync } from 'node:fs';
import { runSpike } from './harness.mjs';
const r = await runSpike(readFileSync(new URL('../out/pitiq-spike.wasm', import.meta.url)));
console.log(JSON.stringify(r));
