import assert from "node:assert/strict";
import { chromium } from "playwright-core";

const base = process.argv[2] ?? "http://127.0.0.1:8787";
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
try {
  const contexts = await Promise.all(
    Array.from({ length: 4 }, () =>
      browser.newContext({
        viewport: { width: 1440, height: 850 },
      }),
    ),
  );
  const [host, ...guests] = await Promise.all(
    contexts.map((context) => context.newPage()),
  );
  await host.goto(base);
  await host.getByRole("button", { name: "Create guest room" }).click();
  await host.waitForURL("**/rooms/*");
  await host.locator("select[name=players]").selectOption("4");
  await host.getByRole("button", { name: "Save settings" }).click();
  await host.getByText("Seat 4 · Virus · Open").waitFor();
  const url = host.url();
  for (const [index, guest] of guests.entries()) {
    await guest.goto(url);
    await guest
      .getByRole("button", { name: `Claim seat ${index + 2}` })
      .click();
    await guest
      .locator("#identity")
      .getByText(`Seat ${index + 2}`)
      .waitFor();
  }
  for (const page of [host, ...guests])
    await page.getByRole("button", { name: "Ready", exact: true }).click();
  await host.getByRole("button", { name: "Start match" }).click();
  const clients = [host, ...guests];
  for (const page of clients)
    await page.getByRole("tab", { name: "Board", exact: true }).waitFor();
  const current = async (page) => {
    const id = new URL(url).pathname.split("/").at(-1);
    return (await page.request.get(`${base}/api/v1/rooms/${id}/view`)).json();
  };
  for (let count = 0; count < 4; count++) {
    const views = await Promise.all(clients.map(current));
    const index = views.findIndex((view) => view.commands.startsWith("setup-"));
    assert(index >= 0);
    const page = clients[index];
    const command = views[index].commands.split(" ")[0];
    const action = page.locator(`[data-open-action="${command}"]`);
    await action.waitFor();
    await action.focus();
    const accepted =
      command === "setup-gnu"
        ? page.waitForResponse(
            (response) => response.url().endsWith("/action") && response.ok(),
          )
        : null;
    await page.keyboard.press("Enter");
    if (command !== "setup-gnu") {
      const sizes = {
        "setup-microsoft": 4,
        "setup-ibm": 2,
        "setup-virus": 2,
        "setup-worm": 2,
      };
      for (let step = 0; step < sizes[command]; step++) {
        const option = page.locator("[data-next-option]").first();
        await option.waitFor();
        await option.press("Enter");
      }
      const response = page.waitForResponse((result) =>
        result.url().endsWith("/action"),
      );
      await page.locator("[data-submit-choice]").press("Enter");
      const submitted = await response;
      assert(submitted.ok(), `${command} · ${await submitted.text()}`);
      await page
        .locator(`[data-revision="${views[index].revision + 1}"]`)
        .waitFor();
    } else {
      await accepted;
    }
  }
  await host.getByRole("button", { name: "Show node list" }).focus();
  await host.keyboard.press("Enter");
  await host.getByRole("button", { name: /A1 Compute/ }).focus();
  await host.keyboard.press("Enter");
  await host
    .getByRole("button", { name: "Info: Clearing A1", exact: true })
    .press("Enter");
  await host
    .locator(":popover-open")
    .getByText("Node suit · Compute")
    .waitFor();
  await host.keyboard.press("Escape");
  await host.setViewportSize({ width: 1280, height: 800 });
  const rail = host.locator(".map-dock");
  const bounds = await rail.boundingBox();
  await host.context().setOffline(true);
  await host
    .locator("#status")
    .getByText("Connection interrupted. Reconnecting…")
    .waitFor();
  assert.deepEqual(await rail.boundingBox(), bounds);
  await host.context().setOffline(false);
  await host.locator("#status").getByText("Reconnected.").waitFor();
  assert.deepEqual(await rail.boundingBox(), bounds);
  await host.setViewportSize({ width: 1440, height: 850 });
  const before = await current(host);
  await host.reload();
  await host.getByRole("tab", { name: "Board", exact: true }).waitFor();
  assert.deepEqual(await current(host), before);
  assert.equal(
    await host.evaluate(() => document.documentElement.scrollWidth),
    1440,
  );
  console.log(
    "Four browser guests completed setup using keyboard submissions and recovered a desktop seat after refresh.",
  );
} finally {
  await browser.close();
}
