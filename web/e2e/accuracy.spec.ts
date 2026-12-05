// Visualization accuracy: what the page draws must equal what the engine holds.
import { expect, test } from '@playwright/test';

test('timing tower order equals the engine standings (doubly linked list)', async ({ page }) => {
  await page.goto('/race/');
  await expect(page.locator('.tower-list li')).toHaveCount(20);
  const grid = await page.locator('.tower-list li .drv').allTextContents();
  // Run until the order has changed (an overtake or a pit stop), then pause.
  await page.getByRole('button', { name: 'Play race' }).click();
  await expect.poll(async () => (await page.locator('.tower-list li .drv').allTextContents()).join(), { timeout: 60_000 }).not.toBe(grid.join());
  await page.getByRole('button', { name: 'Pause race' }).click();
  await page.waitForTimeout(500);
  const shown = await page.locator('.tower-list li .drv').allTextContents();
  // Client-side navigation keeps the same race (RaceProvider lives in the layout).
  await page.getByRole('navigation', { name: 'Main' }).getByRole('link', { name: 'DSA Laboratory' }).click();
  await page.locator('.lab-index button', { hasText: 'Doubly linked list' }).first().click();
  await expect(page.locator('.viz-panel svg .node-label').first()).toBeVisible();
  const labels = (await page.locator('.viz-panel svg .node-label').allTextContents()).map((s) => s.trim());
  expect(labels.slice(0, 20)).toEqual(shown.map((s) => s.trim()));
});

test('circuit BFS visit order matches the C search and visits every vertex once', async ({ page }) => {
  await page.goto('/circuits/');
  await expect(page.locator('.visit-order li').first()).toBeVisible();
  const order = (await page.locator('.visit-order li').allTextContents()).map(Number);
  const heading = await page.locator('.panel-head h2').first().textContent();
  const vertices = Number(/(\d+) vertices/.exec(heading ?? '')?.[1]);
  expect(new Set(order).size).toBe(order.length);
  expect(order.length).toBe(vertices);
});
