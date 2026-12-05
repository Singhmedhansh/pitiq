// The faculty demo path (docs/FACULTY_DEMO_GUIDE.md), automated.
import { expect, test } from '@playwright/test';

test('faculty demo path: race, safety car, strategy, lab trace, circuit BFS', async ({ page }) => {
  await page.goto('/race/');
  await expect(page.locator('.tower-list li')).toHaveCount(20);
  // Run the race forward and deploy the safety car.
  await page.getByRole('button', { name: 'Safety car', exact: true }).click();
  await page.getByRole('button', { name: 'Play race' }).click();
  await expect(page.locator('.race-strip')).toContainText(/Safety car/i, { timeout: 30_000 });

  await page.goto('/strategy/');
  await expect(page.getByText('Nodes generated').first()).toBeVisible({ timeout: 30_000 });
  await expect(page.getByText(/exhaustive within constraints|budget-limited/i).first()).toBeVisible();
  await expect(page.getByText(/optimal/i)).toHaveCount(0);

  await page.goto('/lab/');
  await page.locator('.lab-index button', { hasText: 'Binary heap' }).first().click();
  await page.locator('.lab-sources button', { hasText: 'Demo' }).first().click();
  await expect(page.locator('.step-message')).toContainText('Step 1 of');
  await page.getByLabel('Next step').click();
  await expect(page.locator('.step-message')).toContainText('Step 2 of');
  await expect(page.locator('.code-panel li.active').first()).toBeVisible();

  await page.goto('/circuits/');
  await page.getByRole('button', { name: 'Depth-first' }).click();
  await expect(page.locator('.visit-order li').first()).toBeVisible();
});
