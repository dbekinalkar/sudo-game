import assert from "node:assert/strict";
import { chromium } from "playwright-core";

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
  await host.getByRole("button", { name: "Create guest room" }).click();
  await host.waitForURL("**/rooms/*");
  await host.locator("select[name=setup]").selectOption("draft");
  await host.getByLabel("AWS", { exact: true }).uncheck();
  await host
    .getByText(/A two-seat draft needs at least three eligible militants/)
    .waitFor();
  await host.getByRole("button", { name: "Save with Standard Setup" }).click();
  await host.waitForFunction(
    () => document.querySelector("select[name=setup]")?.value === "standard",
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
  const view = async (page) => (await page.request.get(api + "/view")).json();

  async function synchronize(revision) {
    await Promise.all(
      pages.map((page) =>
        page.locator(`[data-revision="${revision}"]`).waitFor(),
      ),
    );
  }
  const open = (page, command) =>
    page.locator(`[data-open-action="${command}"]:enabled`).press("Enter");
  const next = (page) => page.locator("[data-next-option]:enabled").first();
  const confirm = (page) => page.locator("[data-submit-choice]:enabled");
  const finish = async (page) => {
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
  assert.equal(opening.draft.length, 3);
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
  assert(await microsoft.locator(".clearing-list [data-next-option]").count());
  await finish(microsoft);
  await synchronize(2);

  const picker = pages[(await view(host)).draftSeat - 1];
  await open(picker, "draft");
  await finish(picker);
  await synchronize(3);
  const pending = await view(picker);
  await open(picker, "setup-" + pending.draftPlacement.faction.toLowerCase());
  await finish(picker);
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
    await open(page, "keep");
    await finish(page);
    await synchronize(5 + index);
  }
  assert.equal((await view(host)).turn, 1);
  console.log(
    "Two-seat Advanced draft, Standard fallback, placement recovery and private starting hands passed.",
  );
} finally {
  await browser.close();
}
