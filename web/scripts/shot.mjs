// Takes screenshots of pages with the system Chrome. Usage: node scripts/shot.mjs <outdir> <path...>
// Env: WIDTH (default 1440), WAIT (ms after load, default 4000), PLAY (1 = press Play first)
import { chromium } from '@playwright/test';
const [outDir, ...paths] = process.argv.slice(2);
const width = Number(process.env.WIDTH || 1440);
const browser = await chromium.launch({ executablePath: '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const page = await browser.newPage({ viewport: { width, height: 1000 } });
const errors = [];
page.on('pageerror', (e) => errors.push(String(e)));
page.on('console', (m) => { if (m.type() === 'error') errors.push(m.text()); });
for (const path of paths) {
  await page.goto(`http://localhost:${process.env.PORT || 4173}${path}`, { waitUntil: 'networkidle' });
  if (process.env.SCRIPT) await page.evaluate(process.env.SCRIPT).catch(() => {});
  await page.waitForTimeout(Number(process.env.WAIT || 4000));
  const name = path.replace(/\//g, '_') || 'root';
  await page.screenshot({ path: `${outDir}/${name || 'home'}-${width}.png`, fullPage: process.env.FULL !== '0' });
}
console.log(errors.length ? 'ERRORS:\n' + errors.join('\n') : 'no console errors');
await browser.close();
