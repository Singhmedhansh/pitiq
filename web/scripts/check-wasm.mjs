// Fails the build if public/pitiq.wasm is missing (run scripts/build-wasm.sh first).
import { existsSync, statSync } from 'node:fs';
const path = new URL('../public/pitiq.wasm', import.meta.url);
if (!existsSync(path)) {
  console.error('public/pitiq.wasm is missing: run ../scripts/build-wasm.sh first.');
  process.exit(1);
}
console.log(`pitiq.wasm present (${statSync(path).size} bytes)`);
