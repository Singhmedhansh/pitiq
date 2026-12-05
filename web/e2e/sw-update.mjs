// Service-worker update test (review finding): after a redeploy that removes
// the old build's hashed chunks, a tab that is already open must keep working
// (it keeps the old worker and cache) and be offered "Reload" for the new one.
import { chromium } from '@playwright/test';
import { cpSync, readdirSync, rmSync, readFileSync, writeFileSync } from 'node:fs';
import { spawn } from 'node:child_process';
import { join } from 'node:path';

const site = '/tmp/pitiq-sw-site';
const port = 4180;
rmSync(site, { recursive: true, force: true });
cpSync(new URL('../out/', import.meta.url).pathname, site, { recursive: true });
const server = spawn('node', [new URL('../scripts/serve.mjs', import.meta.url).pathname, String(port)], { env: { ...process.env, OUT_DIR: site }, stdio: 'ignore' });
await new Promise((r) => setTimeout(r, 800));
const results = [];
let ok = true;
const check = (pass, label) => { results.push(`${pass ? 'PASS' : 'FAIL'} ${label}`); ok = ok && pass; };
const browser = await chromium.launch({ executablePath: process.env.CHROME_PATH || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
try {
  const page = await browser.newPage();
  await page.goto(`http://localhost:${port}/`, { waitUntil: 'networkidle' });
  await page.waitForFunction(() => !!navigator.serviceWorker.controller, null, { timeout: 30000 });
  await page.waitForFunction(() => document.querySelector('.hero-meta')?.textContent?.includes('events processed'), null, { timeout: 30000 });

  // "Redeploy": a new service worker version, and the old build's chunks are gone.
  const chunks = join(site, '_next/static/chunks');
  for (const name of readdirSync(chunks)) rmSync(join(chunks, name));
  writeFileSync(join(site, 'sw.js'), readFileSync(join(site, 'sw.js'), 'utf8').replace(/const CACHE = 'pitiq-[^']+'/, "const CACHE = 'pitiq-redeployed'").replace(/const PRECACHE = \[[^\]]*\]/, "const PRECACHE = ['/']"));
  await page.evaluate(async () => { const reg = await navigator.serviceWorker.getRegistration(); await reg.update(); });
  // Poll (an async predicate in waitForFunction would resolve at once).
  let waiting = false;
  for (let i = 0; i < 60 && !waiting; i++) {
    waiting = await page.evaluate(async () => !!(await navigator.serviceWorker.getRegistration())?.waiting);
    if (!waiting) await page.waitForTimeout(500);
  }
  const controllerIsOld = await page.evaluate(async () => {
    const reg = await navigator.serviceWorker.getRegistration();
    return !!reg?.waiting && navigator.serviceWorker.controller?.scriptURL === reg.active?.scriptURL && reg.active !== reg.waiting;
  });
  check(waiting && controllerIsOld, 'new worker waits instead of taking over the open tab');

  // The open tab still works, including client-side navigation that needs old chunks.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Circuit Explorer' }).click();
  const explorer = await page.waitForFunction(() => document.querySelectorAll('.visit-order li').length > 10, null, { timeout: 20000 }).then(() => true).catch(() => false);
  check(explorer, 'open tab keeps working after the redeploy (navigation + engine)');
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Performance' }).click();
  const bench = await page.waitForFunction(() => document.body.textContent.includes('Clock resolution'), null, { timeout: 20000 }).then(() => true).catch(() => false);
  check(bench, 'benchmark worker still starts in the open tab');
  const offered = await page.locator('.update-notice').isVisible().catch(() => false);
  check(offered, 'the tab offers to reload for the new version');
} finally {
  await browser.close();
  server.kill();
  rmSync(site, { recursive: true, force: true });
}
console.log(results.join('\n'));
console.log(ok ? 'SW UPDATE: ALL PASS' : 'SW UPDATE: FAILURES');
process.exit(ok ? 0 : 1);
