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
const engineRoot = fileURLToPath(new URL('../../engine/', import.meta.url));
const walkExt = (dir, ext) => readdirSync(dir).flatMap((n) => {
  const p = join(dir, n);
  return statSync(p).isDirectory() ? walkExt(p, ext) : p.endsWith(ext) ? [p] : [];
});
// Headers and the API file are covered by one fingerprint (scripts/gen_source_hashes.py).
const rel = (file) => relative(engineRoot, file).split('\\').join('/');
const fingerprint = createHash('sha256');
for (const file of [...walkExt(join(engineRoot, 'include'), '.h'), ...walkExt(join(engineRoot, 'api'), '.c')]
  .sort((a, b) => (rel(a) < rel(b) ? -1 : rel(a) > rel(b) ? 1 : 0))) {
  fingerprint.update(rel(file)).update('\0').update(readFileSync(file));
}
if (!wasm.includes(fingerprint.digest('hex'))) {
  console.error('public/pitiq.wasm was not built from the current engine headers or engine/api/pitiq_api.c.');
  console.error('Rebuild it with ../scripts/build-wasm.sh');
  process.exit(1);
}
const stale = walk(engineSrc).filter((file) => !wasm.includes(createHash('sha256').update(readFileSync(file)).digest('hex')));
if (stale.length) {
  console.error(`public/pitiq.wasm was not built from the current C sources. Changed: ${stale.map((f) => relative(engineSrc, f)).join(', ')}`);
  console.error('Rebuild it with ../scripts/build-wasm.sh');
  process.exit(1);
}
console.log(`pitiq.wasm present (${statSync(wasmPath).size} bytes) and matches all ${walk(engineSrc).length} C source files, the headers and the API`);
