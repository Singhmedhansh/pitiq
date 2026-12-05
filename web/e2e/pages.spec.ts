import { expect, test } from '@playwright/test';
import AxeBuilder from '@axe-core/playwright';

const PAGES: [string, string, (page: import('@playwright/test').Page) => Promise<void>][] = [
  ['/', 'PitIQ', async (p) => { await expect(p.locator('.hero-meta')).toContainText('events processed'); }],
  ['/race/', 'Race Control', async (p) => { await expect(p.locator('.tower-list li')).toHaveCount(22); }],
  ['/strategy/', 'Strategy', async (p) => { await expect(p.getByText('Nodes generated').first()).toBeVisible({ timeout: 30_000 }); }],
  ['/lab/', 'Doubly linked list', async (p) => { await expect(p.getByText('Matches compiled engine').first()).toBeVisible(); }],
  ['/performance/', 'Performance Analytics', async (p) => { await expect(p.getByText('Clock resolution')).toBeVisible(); }],
  ['/circuits/', 'Circuit Explorer', async (p) => { await expect(p.locator('.visit-order li').first()).toBeVisible(); }],
  ['/docs/', 'Documentation', async (p) => { await expect(p.locator('.doc-list li')).toHaveCount(14); }],
  ['/docs/report/', 'PitIQ: A Data-Structure', async (p) => { await expect(p.locator('.doc-body h2').first()).toBeVisible(); }],
];

for (const [path, heading, ready] of PAGES) {
  test(`${path} loads, runs the engine and has no serious accessibility violations`, async ({ page }) => {
    const errors: string[] = [];
    page.on('pageerror', (e) => errors.push(String(e)));
    await page.emulateMedia({ reducedMotion: 'reduce' });
    await page.goto(path);
    await expect(page.locator('h1').first()).toContainText(heading);
    await ready(page);
    const axe = await new AxeBuilder({ page }).withTags(['wcag2a', 'wcag2aa', 'wcag21a', 'wcag21aa']).analyze();
    const serious = axe.violations.filter((v) => v.impact === 'serious' || v.impact === 'critical');
    expect(serious.map((v) => `${v.id}: ${v.nodes.length} node(s) e.g. ${v.nodes[0]?.target.join(' ')}`)).toEqual([]);
    expect(errors).toEqual([]);
  });
}
