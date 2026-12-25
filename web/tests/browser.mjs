import assert from "node:assert/strict";
import { chromium } from "playwright-core";

const base = process.argv[2] ?? "http://127.0.0.1:8787";
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
try {
  const contexts = await Promise.all(
    Array.from({ length: 4 }, (_, index) =>
      browser.newContext({
        viewport: { width: index === 0 ? 390 : 1280, height: 850 },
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
    await page.getByRole("heading", { name: "Your hand" }).waitFor();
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
      const dialog = page.getByRole("dialog");
      await dialog.waitFor();
      const response = page.waitForResponse((result) =>
        result.url().endsWith("/action"),
      );
      await dialog.getByRole("button", { name: "Submit", exact: true }).focus();
      await page.keyboard.press("Enter");
      const submitted = await response;
      assert(submitted.ok(), `${command} · ${await submitted.text()}`);
      await dialog.waitFor({ state: "hidden" });
    } else {
      await accepted;
    }
  }
  await host.getByRole("button", { name: "Show node list" }).focus();
  await host.keyboard.press("Enter");
  await host.getByRole("button", { name: /A1 Compute/ }).focus();
  await host.keyboard.press("Enter");
  await host.getByRole("heading", { name: "A1 · Compute" }).waitFor();
  const before = await current(host);
  await host.reload();
  await host.getByRole("heading", { name: "Your hand" }).waitFor();
  assert.deepEqual(await current(host), before);
  assert.equal(
    await host.evaluate(() => document.documentElement.scrollWidth),
    390,
  );
  console.log(
    "Four browser guests completed setup using keyboard submissions and recovered a mobile seat after refresh.",
  );
} finally {
  await browser.close();
}
