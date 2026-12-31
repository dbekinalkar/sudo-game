import assert from "node:assert/strict";
import type { Locator, Page } from "playwright-core";
import type { MatchProjection } from "../client/protocol.ts";
import { chromium } from "playwright-core";

const base = process.argv[2] ?? "http://127.0.0.1:8787";
const mobile = process.env.SUDO_MOBILE === "1";
async function openSection(page: Page, name: string) {
  if (mobile)
    await page.getByRole("button", { name: /^Match menu/ }).tap();
  await page.getByRole("tab", { name, exact: true }).click();
}
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
try {
  const contexts = await Promise.all(
    Array.from({ length: 4 }, () =>
      browser.newContext({
        viewport: mobile
          ? { width: 390, height: 844 }
          : { width: 1440, height: 850 },
        isMobile: mobile,
        hasTouch: mobile,
      }),
    ),
  );
  const activate = (control: Locator) => (mobile ? control.tap() : control.click());
  const submitChoice = (control: Locator) =>
    mobile ? control.tap() : control.press("Enter");
  const [host, ...guests] = await Promise.all(
    contexts.map((context) => context.newPage()),
  );
  const rejected: string[] = [];
  for (const page of [host, ...guests]) {
    page.on("response", (response) => {
      const path = new URL(response.url()).pathname;
      if (path.startsWith("/api/") && response.status() >= 400)
        rejected.push(
          `${response.request().method()} ${path.split("/").at(-1)} ${response.status()}`,
        );
    });
  }
  await host.goto(base);
  // Enter and leave a directory route in the same document before opening a
  // room. A room link and an OAuth callback can still be opened directly.
  await host.getByRole("button", { name: "Create room" }).waitFor();
  await host.evaluate(() => document.body.dataset.navigationProbe = "ready");
  const directories = host.getByRole("navigation", { name: "Site" });
  await activate(directories.getByRole("link", { name: "Public lobbies" }));
  await host.getByRole("heading", { name: "Public lobbies", exact: true }).waitFor();
  await host.goBack();
  await host.getByRole("button", { name: "Create room" }).waitFor();
  assert.equal(await host.evaluate(() => document.body.dataset.navigationProbe), "ready");
  await activate(host.getByRole("button", { name: "Create room" }));
  await host.waitForURL("**/rooms/*");
  await host.locator("select[name=players]").selectOption("4");
  await activate(host.getByRole("button", { name: "Save settings" }));
  await host.getByText("Seat 4 · Virus · Open").waitFor();
  const url = host.url();
  await contexts[0].grantPermissions(["clipboard-read", "clipboard-write"], { origin: base });
  const lobbyControls = host.getByRole("button", { name: "Copy invite" });
  const lobbySettings = host.getByRole("heading", { name: "Match settings" });
  await lobbyControls.scrollIntoViewIfNeeded();
  const settingsPosition = () => lobbySettings.evaluate((heading) => {
    const { top, left } = heading.getBoundingClientRect();
    return [top + window.scrollY, left + window.scrollX];
  });
  const beforeCopy = await settingsPosition();
  await activate(lobbyControls);
  await host.getByRole("status").filter({ hasText: "Invite copied" }).waitFor();
  assert.deepEqual(await settingsPosition(), beforeCopy);
  const ownSeat = (page: Page) =>
    page.getByRole("listitem").filter({
      has: page.getByText("You", { exact: true }),
    });
  await ownSeat(host).filter({ hasText: /^Seat 1 .*Guest [A-F0-9]{6}/ }).waitFor();
  for (const [index, guest] of guests.entries()) {
    await guest.goto(url);
    await guest.getByRole("heading", { name: "Room lobby" }).waitFor();
    assert.equal(await ownSeat(guest).count(), 0);
    await activate(
      guest.getByRole("button", { name: `Claim seat ${index + 2}` }),
    );
    await guest
      .locator("#identity")
      .getByText(`Seat ${index + 2}`)
      .waitFor();
    const seat = ownSeat(guest).filter({
      hasText: new RegExp(`^Seat ${index + 2} .*Guest [A-F0-9]{6}`),
    });
    await seat.waitFor();
    const name = (await seat.locator(".seat-name").textContent())?.trim();
    assert(name);
    const hostRow = host.getByRole("listitem").filter({
      hasText: new RegExp(`^Seat ${index + 2} .*${name}`),
    });
    await hostRow.waitFor();
    assert.equal(await hostRow.getByText("You", { exact: true }).count(), 0);
    await guest.reload();
    await seat.getByText(name, { exact: true }).waitFor();
  }
  for (const page of [host, ...guests])
    await activate(page.getByRole("button", { name: "Ready", exact: true }));
  await activate(host.getByRole("button", { name: "Start match" }));
  const clients = [host, ...guests];
  for (const page of clients)
    await page.locator(".match-shell[data-revision]").waitFor();
  const current = async (page: Page): Promise<MatchProjection> => {
    const id = new URL(url).pathname.split("/").at(-1);
    return (await page.request.get(`${base}/api/v1/rooms/${id}/view`)).json();
  };
  for (let count = 0; count < 4; count++) {
    const views = await Promise.all(clients.map(current));
    const index = views.findIndex((view) => view.commands.startsWith("setup-"));
    assert(index >= 0);
    const page = clients[index];
    await page.bringToFront();
    const command = views[index].commands.split(" ")[0];
    if (mobile) await openSection(page, "Actions");
    const action = page.locator(`[data-open-action="${command}"]:enabled`);
    await action.waitFor();
    if (!mobile) {
      await page.keyboard.press("Tab");
      await action.focus();
      assert(await action.evaluate((node) => node.matches(":focus-visible")));
    }
    const accepted =
      command === "setup-gnu"
        ? page.waitForResponse(
            (response) => response.url().endsWith("/action") && response.ok(),
          )
        : null;
    await submitChoice(action);
    if (command !== "setup-gnu") {
      const sizes: Record<string, number> = {
        "setup-microsoft": 4,
        "setup-ibm": 2,
        "setup-virus": 2,
        "setup-worm": 2,
      };
      for (let step = 0; step < sizes[command]; step++) {
        const option = page.locator("[data-next-option]").first();
        await option.waitFor().catch(async (cause) => {
          const notices = await page.getByRole("status").allTextContents();
          const details = [...notices, ...rejected].filter(Boolean).join(" | ");
          throw new Error(`${command} choice ${step + 1} timed out. ${details}`, {
            cause,
          });
        });
        await submitChoice(option);
      }
      const response = page.waitForResponse((result) =>
        result.url().endsWith("/action"),
      );
      await submitChoice(page.locator("[data-submit-choice]"));
      const submitted = await response;
      assert(submitted.ok(), `${command} · ${await submitted.text()}`);
      await page
        .locator(`[data-revision="${views[index].revision + 1}"]`)
        .waitFor();
    } else {
      await accepted;
    }
  }
  await host.bringToFront();
  assert((await host.locator(".match-app [aria-live]").textContent())?.trim());
  await host.locator('.match-shell[data-revision="4"]').waitFor();
  const start = await current(host);
  const actor = clients[(start.response?.responder ?? start.active) - 1];
  await actor.bringToFront();
  await actor
    .locator(`.match-shell[data-revision="${start.revision}"]`)
    .waitFor();
  if (mobile) await openSection(actor, "Actions");
  const legal = actor.locator("[data-open-action]:enabled");
  await legal.first().waitFor();
  const end = actor.locator('[data-open-action="end"]:enabled');
  const control = (await end.count()) ? end : legal.first();
  const action = await control.getAttribute("data-open-action");
  const submitted = actor.waitForResponse((response) =>
    response.url().endsWith("/action"),
  );
  const confirmAction = actor.locator("[data-submit-choice]:enabled");
  const nextOption = actor.locator("[data-next-option]:enabled").first();
  const followup = confirmAction.or(nextOption).first();
  try {
    await submitChoice(control);
    for (let step = 0; step < 16; step++) {
      const next = await Promise.race([
        submitted.then(() => "sent"),
        followup.waitFor().then(() => "pick"),
      ]);
      if (next === "sent") break;
      if (await confirmAction.count()) {
        await submitChoice(confirmAction);
        break;
      }
      await submitChoice(nextOption);
    }
    const response = await submitted;
    assert(response.ok(), await response.text());
  } catch (error) {
    const screen = await actor.evaluate(() => ({
      status: document.querySelector("#status")?.textContent,
      revision: document.querySelector<HTMLElement>(".match-shell")?.dataset.revision,
      blocked: document.querySelector<HTMLElement>("#app")?.inert,
      draft: Boolean(document.querySelector(".decision-grid")),
    }));
    throw new Error(
      "Could not play " + action + ". " + JSON.stringify(screen),
      { cause: error },
    );
  }
  await host.bringToFront();
  await host.locator(`[data-revision="${start.revision + 1}"]`).waitFor();
  if (mobile) await openSection(host, "Board");

  if (mobile) await host.locator(".clearing-list").waitFor();
  else await submitChoice(host.getByRole("button", { name: "Show node list" }));
  await submitChoice(host.getByRole("button", { name: /A1 Compute/ }));
  await submitChoice(
    host.getByRole("button", { name: "Info: Clearing A1", exact: true }),
  );
  await host
    .locator(":popover-open")
    .getByText("Node suit · Compute")
    .waitFor();
  if (mobile) await host.locator(".board-tools > strong").tap();
  else await host.keyboard.press("Escape");
  await host.locator(":popover-open").waitFor({ state: "hidden" });
  if (!mobile) await host.setViewportSize({ width: 1280, height: 800 });
  if (mobile) await openSection(host, "Actions");
  const rail = host.locator(".map-dock");
  const railBounds = () =>
    rail.evaluate((node) => node.getBoundingClientRect().toJSON());
  await rail.waitFor();
  const bounds = await railBounds();
  assert(bounds.width > 0 && bounds.height > 0);
  await host.context().setOffline(true);
  await host
    .locator("#status")
    .getByText("Connection interrupted. Reconnecting…")
    .waitFor();
  assert.deepEqual(await railBounds(), bounds);
  await host.context().setOffline(false);
  await host.locator("#status").getByText("Reconnected.").waitFor();
  assert.deepEqual(await railBounds(), bounds);
  if (!mobile) await host.setViewportSize({ width: 1440, height: 850 });
  const before = await current(host);
  await host.reload();
  await host.locator(".match-shell[data-revision]").waitFor();
  assert.deepEqual(await current(host), before);
  const top = host.locator(".match-chrome");
  assert.match(await top.getByRole("link", { name: "Home" }).locator("img").getAttribute("src") ?? "", /sudo\.svg$/);
  const scoreGutter = await top.evaluate((node) => {
    const lastScore = node.querySelector(".match-scores li:last-child")!.getBoundingClientRect();
    return node.querySelector(".feedback-tools")!.getBoundingClientRect().left - lastScore.right;
  });
  if (!mobile) assert(scoreGutter > 100, "Desktop scores should stay compact near Home");
  if (mobile) {
    await top.getByRole("button", { name: /^Match menu/ }).tap();
    assert.equal(await host.getByRole("tab").first().textContent(), "Actions");
    await top.getByRole("button", { name: /^Match menu/ }).tap();
    const header = await top.evaluate((node) => {
      const rect = (selector: string) => node.querySelector(selector)!.getBoundingClientRect();
      const rows = [...node.querySelectorAll<HTMLElement>(".match-scores li")].map((item) => item.offsetTop);
      return {
        topLine: [".match-home", "#phone-menu", ".match-viewer", "#match-settings", ".notice-trigger"]
          .map((selector) => rect(selector).top + rect(selector).height / 2),
        settingsAndNotis: rect(".notice-trigger").left - rect("#match-settings").right,
        rows,
      };
    });
    assert(Math.max(...header.topLine) - Math.min(...header.topLine) <= 1);
    assert(header.settingsAndNotis >= 0 && header.settingsAndNotis <= 10);
    assert.deepEqual(header.rows, [header.rows[0], header.rows[0], header.rows[2], header.rows[2]]);
    assert(header.rows[0] < header.rows[2]);
    await openSection(host, "Players");
    const factions = host.getByRole("tablist", { name: "Public information by faction" });
    const virus = factions.getByRole("tab", { name: "Virus", exact: true });
    await virus.tap();
    assert.equal(await virus.getAttribute("aria-selected"), "true");
    await host.getByRole("heading", { name: "Virus · Public information" }).waitFor();
    assert.deepEqual(await host.evaluate(() => {
      const outer = document.scrollingElement!;
      const panel = document.querySelector(".board-workspace")!;
      panel.scrollTop = panel.scrollHeight;
      if (outer.scrollHeight > outer.clientHeight + 1)
        throw new Error(JSON.stringify({
          viewport: innerHeight,
          clientHeight: outer.clientHeight,
          clientWidth: outer.clientWidth,
          scrollWidth: outer.scrollWidth,
          root: outer.scrollHeight,
          origin: scrollY,
          boxes: [...document.body.children].map((node) => ({
            id: node.id,
            bottom: node.getBoundingClientRect().bottom,
            scrollHeight: node.scrollHeight,
          })),
        }));
      return {
        outerScrolls: outer.scrollHeight > outer.clientHeight + 1,
        nestedOverflow: getComputedStyle(panel.querySelector(".tab-scroll")!).overflowY,
        panelOverflow: getComputedStyle(panel).overflowY,
        darkCanvas: getComputedStyle(document.documentElement).backgroundColor === getComputedStyle(document.body).backgroundColor,
      };
    }), { outerScrolls: false, nestedOverflow: "visible", panelOverflow: "auto", darkCanvas: true });
  }
  await openSection(host, "Hand");
  if (mobile) {
    await host.getByRole("button", { name: "Settings", exact: true }).tap();
    await host.getByText("Feedback settings", { exact: true }).waitFor();
    await host.getByRole("button", { name: "Settings", exact: true }).tap();
    if (before.hand.length > 1) {
      const carousel = host.locator("#phone-hand");
      assert.match(await carousel.getAttribute("aria-label") ?? "", /^Card 1 of/);
      const stack = await carousel.evaluate((node) => ({
        active: node.querySelector(".card-tile")!.getBoundingClientRect().height,
        others: [...node.querySelectorAll(".hand-neighbor")].map((card) => card.getBoundingClientRect().height),
        gap: getComputedStyle(node).columnGap,
      }));
      assert.equal(stack.others.length, before.hand.length - 1);
      assert(stack.others.every((height) => height === stack.active));
      assert.equal(stack.gap, "normal");
      await carousel.evaluate((node) => {
        for (const [type, clientX] of [["touchstart", 225], ["touchend", 120]] as const)
          node.dispatchEvent(new TouchEvent(type, { bubbles: true, changedTouches: [
            new Touch({ identifier: 1, target: node, clientX }),
          ] }));
      });
      assert.match(await carousel.getAttribute("aria-label") ?? "", /^Card 2 of/);
      assert.equal(
        await carousel.locator(".card-tile[data-card]").evaluate((card) => card.getBoundingClientRect().height),
        stack.active,
        "The phone card stack should keep its height when cycling",
      );
      await host.setViewportSize({ width: 320, height: 844 });
      const facts = carousel.locator(".card-tile[data-card] .card-facts");
      assert(
        await facts.evaluate((details) => {
          const left = details.firstElementChild?.getBoundingClientRect().left;
          return [...details.children].every((item) => item.getBoundingClientRect().left === left);
        }),
        "Card facts should stack on narrow phones",
      );
      await host.setViewportSize({ width: 390, height: 844 });
    }
  }
  const foreign = (await Promise.all(guests.map(current))).flatMap(
    ({ hand }) => hand,
  );
  const hostHand = new Set(before.hand.map(({ id }) => id));
  const onlyForeign = foreign.filter(({ id }) => !hostHand.has(id));
  assert(onlyForeign.length);
  for (const { id } of onlyForeign)
    assert.equal(
      await host.locator(`.card-tile[data-card="${id}"]`).count(),
      0,
    );
  const handSection = host.getByRole("tabpanel");
  const accessibility = await handSection.ariaSnapshot();
  for (const { name } of onlyForeign.filter(
    ({ name }) => !before.hand.some((card) => card.name === name),
  ))
    assert(
      !accessibility.includes(name),
      "A private opponent card appears in the accessibility tree",
    );

  assert.equal(
    await host.evaluate(() => document.documentElement.scrollWidth),
    mobile ? 390 : 1440,
  );
  await host.context().clearCookies();
  // Cookie deletion in the automation API emits no browser event. Recheck
  // access as it would be checked when the player returns to this tab.
  await host.evaluate(() => document.dispatchEvent(new Event("visibilitychange")));
  await host
    .locator("#status")
    .getByText("Claim a seat to access the match.")
    .waitFor();
  assert.equal(await host.locator(".match-shell").count(), 0);
  assert.equal(await host.locator(".card-tile").count(), 0);
  console.log(
    `Four independent guests joined, played, and reconnected using ${mobile ? "touch" : "keyboard"}.`,
  );
} finally {
  await browser.close();
}
