import assert from "node:assert/strict";
import type { Page } from "playwright-core";
import type { ChoiceView, ChoiceCard } from "../engine/choice-view.mts";
import { chromium } from "playwright-core";
import { awsSetupDistribution } from "../site/setup.mts";

const base = process.argv[2] ?? "http://127.0.0.1:8787";
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
try {
  const pages = await Promise.all(
    [1, 2].map(async () => {
      const context = await browser.newContext({
        viewport: { width: 1280, height: 800 },
      });
      return context.newPage();
    }),
  );
  const [host, guest] = pages;
  await host.goto(base);
  await host.getByRole("button", { name: "Create room" }).click();
  await host.waitForURL("**/rooms/*");
  await host.locator("select[name=setup]").selectOption("draft");
  await host.getByLabel("AWS", { exact: true }).uncheck();
  await host
    .getByText(/A two-seat draft needs at least three eligible militants/)
    .waitFor();
  await host.getByRole("button", { name: "Save with Standard Setup" }).click();
  await host.waitForFunction(
    () => document.querySelector<HTMLSelectElement>("select[name=setup]")?.value === "standard",
  );
  await host.locator("select[name=setup]").selectOption("draft");
  await host.getByLabel("AWS", { exact: true }).check();
  await host.getByRole("button", { name: "Save settings" }).click();
  const url = host.url();
  const api = base + "/api/v1" + new URL(url).pathname;
  await host.waitForFunction(
    async (api) =>
      (await (await fetch(api + "/lobby")).json()).config.setup === "draft",
    api,
  );
  await guest.goto(url);
  await guest.getByRole("button", { name: "Claim seat 2" }).click();
  for (const page of pages)
    await page.getByRole("button", { name: "Ready", exact: true }).click();
  await host.getByRole("button", { name: "Start match" }).click();
  for (const page of pages)
    await page.getByRole("tab", { name: "Board" }).waitFor();
  const view = async (page: Page): Promise<ChoiceView & { turn: number; draftOrder: number[]; draftSeat: number }> => (await page.request.get(api + "/view")).json();

  async function synchronize(revision: number) {
    await Promise.all(
      pages.map((page) =>
        page.locator(`[data-revision="${revision}"]`).waitFor(),
      ),
    );
  }
  const open = (page: Page, command: string) =>
    page.locator(`[data-open-action="${command}"]:enabled`).press("Enter");
  const next = (page: Page) => page.locator("[data-next-option]:enabled").first();
  const confirm = (page: Page) => page.locator("[data-submit-choice]:enabled");
  const finish = async (page: Page) => {
    for (let step = 0; step < 8; step++) {
      await confirm(page).or(next(page)).first().waitFor();
      if (await confirm(page).count()) {
        await confirm(page).press("Enter");
        return;
      }
      await next(page).press("Enter");
    }
    throw new Error("Setup draft did not reach confirmation");
  };

  const opening = await view(host);
  assert.equal(opening.draft?.length, 3);
  assert.equal(opening.draftOrder.length, 2);
  const microsoft = pages[opening.draftSeat - 1];
  await open(microsoft, "draft");
  await microsoft.locator('[data-next-option="microsoft"]').press("Enter");
  await confirm(microsoft).press("Enter");
  await synchronize(1);
  await open(microsoft, "setup-microsoft");
  const first = await next(microsoft).getAttribute("data-node");
  assert(first);
  await next(microsoft).press("Enter");
  await microsoft
    .locator(".choice-trail")
    .getByText(new RegExp(first))
    .waitFor();
  await microsoft.reload();
  await microsoft
    .locator(".choice-trail")
    .getByText(new RegExp(first))
    .waitFor();
  await microsoft.getByRole("button", { name: "Show node list" }).click();
  await microsoft.locator(".clearing-list [data-next-option]").first().waitFor();
  await finish(microsoft);
  await synchronize(2);

  const picker = pages[(await view(host)).draftSeat - 1];
  await open(picker, "draft");
  await picker.locator('[data-next-option="aws"]').press("Enter");
  await finish(picker);
  await synchronize(3);
  const pending = await view(picker);
  assert.equal(pending.draftPlacement?.faction, "AWS");
  await open(picker, "setup-aws");
  await next(picker).waitFor();
  const legalHomes = await picker.locator("[data-next-option]").evaluateAll(
    (controls) => controls.map((control) => (control as HTMLElement).dataset.nextOption),
  );
  const home = legalHomes.find((id) => id !== undefined && awsSetupDistribution(pending, id).extras === 2);
  assert(home, "Fixture needs a homeland with two extra-process choices");
  const site = (id: string) => picker.locator(`button[data-node="${id}"]`);
  await site(home).click();
  await picker.getByText(/0 of 2 extra-process clearings selected/).waitFor();
  const [extraA, extraB, extraC] = awsSetupDistribution(pending, home).neighbors;
  await site(extraB).click();
  await site(extraA).click();
  await picker.getByText(/2 of 2 extra-process clearings selected/).waitFor();
  await picker.setViewportSize({ width: 390, height: 860 });
  const toggleMap = picker.getByRole("button", { name: "Show node list" });
  if (await toggleMap.count()) await toggleMap.click();
  await site(extraB).click();
  assert.equal(await site(extraB).getAttribute("aria-pressed"), "false");
  const confirmPlacement = picker.getByRole("button", { name: "Confirm AWS placement" });
  assert(await confirmPlacement.isDisabled());
  await site(extraC).click();
  const placed = picker.waitForResponse((response) => response.url().endsWith("/action"));
  await confirmPlacement.click();
  const accepted = await placed;
  assert(accepted.ok(), await accepted.text());
  assert.deepEqual(accepted.request().postDataJSON().args, [home, extraA, extraC]);
  await picker.setViewportSize({ width: 1280, height: 800 });
  await synchronize(4);

  for (const [index, page] of pages.entries()) {
    const before = await view(page);
    assert.equal(before.hand.length, 5);
    assert.equal(
      (await view(pages[1 - index])).hand.some(({ id }) =>
        before.hand.some((card) => card.id === id),
      ),
      false,
    );
    const confirm = page.getByRole("button", { name: "Confirm starting hand" });
    await confirm.waitFor();
    assert(await confirm.isDisabled());
    const picks = before.hand.slice(0, 3).reverse();
    const choice = (card: ChoiceCard) => page.locator(`#keep-card-${card.id}`);
    for (const card of picks) await choice(card).click();
    assert(await confirm.isEnabled());
    await choice(picks[0]).click();
    assert(await confirm.isDisabled());
    await choice(picks[0]).click();
    const submitted = page.waitForResponse((response) => response.url().endsWith("/action"));
    await confirm.click();
    assert((await submitted).ok());
    await synchronize(5 + index);
  }
  assert.equal((await view(host)).turn, 1);
  await picker.getByRole("tab", { name: "Players" }).click();
  await picker.getByRole("tab", { name: "AWS", exact: true }).click();
  const services = picker.locator(".managed-service");
  assert.equal(await services.count(), 9);
  const heading = picker.getByRole("heading", { name: /Managed services/ });
  assert.equal(await heading.getByRole("button", { name: "Info: Managed service" }).count(), 1);
  const service = picker.getByRole("button", { name: "Info: Transit Gateway" });
  const beforeHelp = await service.boundingBox();
  await service.click();
  await picker.locator(":popover-open").getByText("Take a move.").waitFor();
  assert.deepEqual(await service.boundingBox(), beforeHelp);
  await picker.keyboard.press("Escape");
  const beforeLeaving = await view(host);
  await host.getByRole("link", { name: "Home", exact: true }).click();
  await host.waitForURL(base + "/");
  await host.goto(url);
  await host.locator(`[data-revision="${beforeLeaving.revision}"]`).waitFor();
  assert.deepEqual(await view(host), beforeLeaving);
  console.log(
    "Two-seat Advanced draft, Standard fallback, placement recovery and private starting hands passed.",
  );
} finally {
  await browser.close();
}
