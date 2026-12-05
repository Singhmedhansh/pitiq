// Fails the build if public/pitiq.wasm is missing or was built from different
// C sources than the ones in engine/src. The WASM embeds the SHA-256 of every
// .c file it was compiled from (engine/generated/source_hashes.h); each hash of
// the current sources must appear in the binary. This lets the binary be
// committed (hosting has no WASI SDK) without ever shipping a stale engine.
import { createHash } from 'node:crypto';
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';

const wasmPath = fileURLToPath(new URL('../public/pitiq.wasm', import.meta.url));
const engineSrc = fileURLToPath(new URL('../../engine/src/', import.meta.url));
if (!existsSync(wasmPath)) {
  console.error('public/pitiq.wasm is missing: run ../scripts/build-wasm.sh first.');
  process.exit(1);
}
const wasm = readFileSync(wasmPath).toString('latin1');
const walk = (dir) => readdirSync(dir).flatMap((n) => {
  const p = join(dir, n);
  return statSync(p).isDirectory() ? walk(p) : p.endsWith('.c') ? [p] : [];
});
const stale = walk(engineSrc).filter((file) => !wasm.includes(createHash('sha256').update(readFileSync(file)).digest('hex')));
if (stale.length) {
  console.error(`public/pitiq.wasm was not built from the current C sources. Changed: ${stale.map((f) => relative(engineSrc, f)).join(', ')}`);
  console.error('Rebuild it with ../scripts/build-wasm.sh');
  process.exit(1);
}
console.log(`pitiq.wasm present (${statSync(wasmPath).size} bytes) and matches all ${walk(engineSrc).length} C source files`);
