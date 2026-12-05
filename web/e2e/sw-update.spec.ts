import { execFileSync } from 'node:child_process';
import { expect, test } from '@playwright/test';

test('an open tab keeps working after a redeploy and is offered a reload', () => {
  const output = execFileSync('node', ['e2e/sw-update.mjs'], { encoding: 'utf8', timeout: 180_000 });
  console.log(output);
  expect(output).toContain('SW UPDATE: ALL PASS');
});
