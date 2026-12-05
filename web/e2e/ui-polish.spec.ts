import { expect, test } from '@playwright/test';

test('strategy tree has a readable path, branch inspection, and step controls', async ({page}) => {
  await page.goto('/strategy/');
  await expect(page.locator('.recommended-path li').first()).toBeVisible({timeout:30000});
  const pathCount = await page.locator('.tree-scroll g[role=button]').count();
  await page.getByRole('button',{name:'Full tree'}).click();
  await expect.poll(()=>page.locator('.tree-scroll g[role=button]').count()).toBeGreaterThan(pathCount);
  await page.locator('.tree-scroll g[role=button]').first().focus();
  await expect(page.locator('.tree-detail')).not.toContainText('Select a node');
  await page.getByRole('button',{name:'Next node'}).click();
  await expect(page.locator('.tree-toolbar')).toContainText('Visited 1 of');
  await page.getByRole('button',{name:'Recommended path',exact:true}).click();
  await expect(page.locator('.recommended-path li').first()).toBeVisible();
});

test('race map labels and sampled telemetry can be switched', async ({page}) => {
  await page.goto('/race/');
  await expect(page.locator('.tower-list li')).toHaveCount(20);
  await page.getByRole('button',{name:'Show all drivers'}).click();
  await expect(page.locator('.circuit-map .car-label')).toHaveCount(20);
  await page.getByRole('button',{name:'Focus labels'}).click();
  await expect.poll(async () => page.locator('.circuit-map .car-label').count()).toBeLessThanOrEqual(2);
  await page.getByRole('button',{name:'Tyre age',exact:true}).click();
  await expect(page.getByRole('button',{name:'Tyre age',exact:true})).toHaveAttribute('aria-pressed','true');
});
