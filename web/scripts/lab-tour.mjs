// Clicks every structure in the DSA Lab, opens its first demonstration, steps forward, and screenshots it.
import { chromium } from '@playwright/test';
const outDir = process.argv[2] || '/tmp/lab';
const browser = await chromium.launch({ executablePath: '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const page = await browser.newPage({ viewport: { width: Number(process.env.WIDTH || 1440), height: 1000 } });
const errors = [];
page.on('pageerror', (e) => errors.push(String(e)));
page.on('console', (m) => { if (m.type() === 'error' && !m.text().includes('404')) errors.push(m.text()); });
await page.goto(`http://localhost:4173/lab/`, { waitUntil: 'networkidle' });
await page.waitForTimeout(2500);
const names = await page.$$eval('.lab-index button', (b) => b.map((x) => x.textContent));
for (const [i, name] of names.entries()) {
  await page.click(`.lab-index li:nth-of-type(1) >> nth=0`).catch(() => {});
  await page.locator('.lab-index button', { hasText: name }).first().click();
  await page.waitForTimeout(900);
  const demo = page.locator('.lab-sources button', { hasText: 'Demo' }).first();
  if (await demo.count()) {
    await demo.click();
    await page.waitForTimeout(600);
    for (let s = 0; s < Number(process.env.STEPS || 3); s++) await page.getByLabel('Next step').click().catch(() => {});
    await page.waitForTimeout(400);
  }
  const msg = await page.locator('.step-message').textContent().catch(() => '');
  console.log(`${i} ${name}: ${msg}`);
  await page.screenshot({ path: `${outDir}/lab-${String(i).padStart(2, '0')}.png`, fullPage: false });
}
console.log(errors.length ? 'ERRORS:\n' + errors.join('\n') : 'no console errors');
await browser.close();
