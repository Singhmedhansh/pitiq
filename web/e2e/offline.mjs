// Offline test: one online visit installs the service worker; then the network
// is cut and every page must load from the cache with the engine working.
import { chromium } from '@playwright/test';
const browser = await chromium.launch({ executablePath: process.env.CHROME_PATH || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const context = await browser.newContext({ viewport: { width: 1440, height: 900 } });
const page = await context.newPage();
const results = [];
await page.goto('http://localhost:4173/', { waitUntil: 'networkidle' });
await page.evaluate(async () => { await navigator.serviceWorker.ready; });
await page.waitForFunction(async () => (await caches.keys()).some((k) => k.startsWith('pitiq-')) && !!navigator.serviceWorker.controller, null, { timeout: 30000 }).catch(() => {});
const cached = await page.evaluate(async () => { const key = (await caches.keys()).find((k) => k.startsWith('pitiq-')); return key ? (await (await caches.open(key)).keys()).length : 0; });
results.push(`service worker controlling page: ${await page.evaluate(() => !!navigator.serviceWorker.controller)}; cached files: ${cached}`);
await context.setOffline(true);
const check = async (path, probe, label) => {
  await page.goto(`http://localhost:4173${path}`, { waitUntil: 'load' });
  const ok = await page.waitForFunction(probe, null, { timeout: 15000 }).then(() => true).catch(() => false);
  results.push(`${ok ? 'PASS' : 'FAIL'} offline ${path}: ${label}`);
  return ok;
};
let all = true;
all = (await check('/', () => document.querySelector('.hero-meta')?.textContent?.includes('events processed'), 'engine running in the hero')) && all;
all = (await check('/race/', () => document.querySelectorAll('.tower-list li').length === 22, 'timing tower with 22 cars')) && all;
all = (await check('/lab/', () => document.body.textContent.includes('Matches compiled engine'), 'C source verified against engine')) && all;
all = (await check('/circuits/', () => document.querySelectorAll('.visit-order li').length > 10, 'BFS ran in C')) && all;
all = (await check('/strategy/', () => document.body.textContent.includes('Recommended') && document.body.textContent.includes('Nodes generated'), 'tree search ran in the strategy worker')) && all;
all = (await check('/performance/', () => document.body.textContent.includes('Clock resolution'), 'bench worker started')) && all;
// Soft navigation (client-side link) while offline.
await page.goto('http://localhost:4173/', { waitUntil: 'load' });
await page.click('nav >> text=Circuit Explorer');
const soft = await page.waitForFunction(() => location.pathname === '/circuits/' && document.querySelectorAll('.visit-order li').length > 10, null, { timeout: 15000 }).then(() => true).catch(() => false);
results.push(`${soft ? 'PASS' : 'FAIL'} offline link navigation / -> /circuits/`);
all = all && soft;
console.log(results.join('\n'));
console.log(all ? 'OFFLINE: ALL PASS' : 'OFFLINE: FAILURES');
await browser.close();
process.exit(all ? 0 : 1);
