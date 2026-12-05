// The DSA Laboratory shows C source extracted at build time. This checks that
// every file in that bundle is byte-identical to the file the WASM was built
// from (same check the page does with crypto.subtle, here with node:crypto).
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { engine } from './engine';

describe('C source shown in the Lab', () => {
  it('matches the SHA-256 embedded in the compiled engine for every file', async () => {
    const e = await engine();
    const hashes: Record<string, string> = e.json(e.exports.api_source_hashes_json());
    const bundle = JSON.parse(readFileSync(new URL('../../src/lab/generated/sources.json', import.meta.url), 'utf8'));
    const files = Object.entries(bundle.files) as [string, { text: string }][];
    expect(files.length).toBeGreaterThan(30);
    for (const [name, file] of files) {
      expect(hashes[name], name).toBe(createHash('sha256').update(file.text).digest('hex'));
    }
  });
  it('every region points at real lines of its file', () => {
    const bundle = JSON.parse(readFileSync(new URL('../../src/lab/generated/sources.json', import.meta.url), 'utf8'));
    for (const [name, region] of Object.entries(bundle.regions) as [string, { file: string; start: number; end: number }][]) {
      const lines = bundle.files[region.file].text.split('\n').length;
      expect(region.start, name).toBeGreaterThan(0);
      expect(region.end, name).toBeLessThanOrEqual(lines);
    }
  });
});
