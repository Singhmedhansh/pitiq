import { execFileSync } from 'node:child_process';
import { test, expect } from '@playwright/test';

// Runs e2e/offline.mjs (one online visit, then every page with the network cut).
test('every page works offline after one visit', () => {
  const output = execFileSync('node', ['e2e/offline.mjs'], { encoding: 'utf8', timeout: 180_000 });
  console.log(output);
  expect(output).toContain('OFFLINE: ALL PASS');
});
