// Opens the Performance page, runs the quick suite to completion, screenshots it and saves the downloaded JSON.
import { chromium } from '@playwright/test';
const [outPng, outJson] = process.argv.slice(2);
const browser = await chromium.launch({ executablePath: '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const page = await browser.newPage({ viewport: { width: Number(process.env.WIDTH || 1440), height: 1000 }, acceptDownloads: true });
const errors = [];
page.on('pageerror', (e) => errors.push(String(e)));
await page.goto('http://localhost:4173/performance/', { waitUntil: 'networkidle' });
await page.getByRole('button', { name: 'Run all benchmarks' }).click();
const t0 = Date.now();
await page.waitForFunction(() => document.querySelector('.run-status')?.textContent?.startsWith('Finished'), null, { timeout: 600000 });
console.log(`quick suite finished in ${((Date.now() - t0) / 1000).toFixed(1)} s`);
console.log(await page.locator('.env').textContent());
if (outJson) {
  const [download] = await Promise.all([page.waitForEvent('download'), page.getByRole('button', { name: 'Download results (JSON)' }).click()]);
  await download.saveAs(outJson);
}
await page.screenshot({ path: outPng, fullPage: true });
console.log(errors.length ? 'ERRORS:\n' + errors.join('\n') : 'no page errors');
await browser.close();
