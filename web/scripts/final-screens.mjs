// Final screenshots of every page in a meaningful state (race running, search
// done, benchmarks measured), at desktop width plus phone width.
// Usage: node scripts/final-screens.mjs <outDir>   (needs `npm run serve` running)
import { chromium } from '@playwright/test';

const outDir = process.argv[2] || '/tmp/final';
const base = 'http://localhost:4173';
const browser = await chromium.launch({ executablePath: process.env.CHROME_PATH || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const errors = [];

async function session(width, height) {
  const page = await browser.newPage({ viewport: { width, height } });
  page.on('pageerror', (e) => errors.push(`${width}: ${e}`));
  return page;
}
const shot = (page, name, full = true) => page.screenshot({ path: `${outDir}/${name}.png`, fullPage: full });

for (const [width, height, suffix] of [[1440, 900, 'desktop'], [390, 844, 'phone']]) {
  const page = await session(width, height);

  // 1. Overview: race running in the hero, explainer mid-way.
  await page.goto(`${base}/`, { waitUntil: 'networkidle' });
  await page.waitForTimeout(6000);
  await shot(page, `01-overview-${suffix}`);

  // 2. Race Control: run ~15 laps at high speed, select a car.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Race Control' }).click();
  await page.locator('.tower-list li').first().waitFor();
  await page.getByRole('button', { name: 'Pause race' }).click().catch(() => {});
  await page.getByLabel('Simulation speed').selectOption('64');
  await page.getByRole('button', { name: 'Play race' }).click().catch(() => {});
  await page.waitForFunction(() => Number(document.querySelector('.strip-lap strong')?.textContent) >= 15, null, { timeout: 120000 }).catch(() => {});
  await page.getByRole('button', { name: 'Pause race' }).click().catch(() => {});
  await page.locator('.tower-list li button').nth(3).click();
  await page.waitForTimeout(1200);
  await shot(page, `02-race-control-${suffix}`);

  // 3. Strategy Lab: the search runs on load for the selected car.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Strategy Lab' }).click();
  await page.getByText('Nodes generated').first().waitFor({ timeout: 60000 });
  await page.waitForTimeout(1500);
  await shot(page, `03-strategy-lab-${suffix}`);

  // 4. DSA Laboratory: heap demonstration, a few steps in.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'DSA Laboratory' }).click();
  await page.locator('.lab-index button', { hasText: 'Binary heap' }).first().click();
  await page.locator('.lab-sources button', { hasText: 'Demo' }).first().click();
  for (let i = 0; i < 6; i++) await page.getByLabel('Next step').click();
  await page.waitForTimeout(800);
  await shot(page, `04-dsa-laboratory-${suffix}`);

  // 5. Performance: quick suite measured now.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Performance' }).click();
  await page.getByRole('button', { name: 'Run all benchmarks' }).click();
  await page.waitForFunction(() => document.querySelector('.run-status')?.textContent?.startsWith('Finished'), null, { timeout: 300000 });
  await shot(page, `05-performance-${suffix}`);

  // 6. Circuit Explorer: Silverstone, depth-first, part-way through.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Circuit Explorer' }).click();
  await page.getByRole('button', { name: /Silverstone/ }).click();
  await page.getByRole('button', { name: 'Depth-first' }).click();
  await page.waitForTimeout(3500);
  await shot(page, `06-circuit-explorer-${suffix}`);

  // 7. Documentation: index and the academic report.
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'Documentation' }).click();
  await page.waitForTimeout(800);
  await shot(page, `07-documentation-${suffix}`);
  await page.goto(`${base}/docs/report/`, { waitUntil: 'networkidle' });
  await shot(page, `08-academic-report-${suffix}`, false);
  await page.close();
}
console.log(errors.length ? `PAGE ERRORS:\n${errors.join('\n')}` : 'no page errors');
await browser.close();
