// Screenshots every page at several widths and reports horizontal overflow
// (the page wider than the viewport) and the elements that cause it.
import { chromium } from '@playwright/test';
const outDir = process.argv[2] || '/tmp/resp';
const widths = (process.env.WIDTHS || '1440,1024,768,390').split(',').map(Number);
const paths = (process.env.PATHS || '/,/race/,/strategy/,/lab/,/performance/,/circuits/,/docs/').split(',');
const browser = await chromium.launch({ executablePath: '/usr/bin/google-chrome', args: ['--no-sandbox'] });
let problems = 0;
for (const width of widths) {
  const page = await browser.newPage({ viewport: { width, height: 900 }, reducedMotion: 'reduce' });
  const errors = [];
  page.on('pageerror', (e) => errors.push(String(e)));
  for (const path of paths) {
    const response = await page.goto(`http://localhost:4173${path}`, { waitUntil: 'networkidle' });
    if (!response || response.status() >= 400) { console.log(`${width} ${path}: HTTP ${response?.status()}`); continue; }
    await page.waitForTimeout(2500);
    const overflow = await page.evaluate(() => {
      const vw = document.documentElement.clientWidth;
      const wide = [...document.querySelectorAll('body *')].filter((el) => {
        const r = el.getBoundingClientRect();
        if (r.right <= vw + 1 || r.width === 0) return false;
        for (let p = el.parentElement; p; p = p.parentElement) {
          const s = getComputedStyle(p);
          if (/(auto|scroll|hidden)/.test(s.overflowX)) return false;
        }
        return true;
      }).slice(0, 4).map((el) => `${el.tagName.toLowerCase()}.${[...el.classList].join('.')} (${Math.round(el.getBoundingClientRect().right)}px)`);
      return { scroll: document.documentElement.scrollWidth, vw, wide };
    });
    const bad = overflow.scroll > overflow.vw + 1;
    if (bad) problems++;
    console.log(`${width} ${path}: ${bad ? `OVERFLOW ${overflow.scroll}>${overflow.vw} ${overflow.wide.join(', ')}` : 'ok'}`);
    await page.screenshot({ path: `${outDir}/${width}${path.replace(/\//g, '_')}.png`, fullPage: true });
  }
  if (errors.length) console.log(`${width} page errors:\n${errors.join('\n')}`);
  await page.close();
}
console.log(`${problems} overflow problem(s)`);
await browser.close();
