import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { chromium } from "playwright-core";
import createEngine from "../dist/engine/sudo_core.mjs";
import { engineCall } from "../engine/bridge.mjs";
import { legalActions, actionText, legalChoices } from "../engine/choices.mjs";

const base = process.argv[2] ?? "http://127.0.0.1:8787";
assert(process.argv[3], "Supply the native sudo_game executable.");
const native = resolve(process.argv[3]);
const fixtures = await readFile(
  new URL("../../game/tests/terminal_victory.py", import.meta.url),
  "utf8",
);
const wasmBinary = await readFile(
  new URL("../dist/engine/sudo_core.wasm", import.meta.url),
);
const engine = await createEngine({ wasmBinary });
const call = (operation, ...args) =>
  JSON.parse(engineCall(engine, operation, ...args));
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
const room = "/rooms/0123456789abcdef0123456789abcdef";
const temporary = await mkdtemp(join(tmpdir(), "sudo-browser-replay-"));

async function attach(context, seat, debug = false, project = (view) => view) {
  // Intercept the regular game API to pin test seeds. Production rooms
  // generate and retain their own seed.
  await context.route("**/api/v1/rooms/**", async (route) => {
    const url = new URL(route.request().url());
    if (url.pathname.endsWith("/lobby"))
      return route.fulfill({ json: { started: true, seat, revision: 0 } });
    if (url.pathname.endsWith("/view"))
      return route.fulfill({ json: project(call("view", seat)) });
    if (url.pathname.endsWith("/choices")) {
      const { revision, command, prefix = [] } = route.request().postDataJSON();
      const view = call("view", seat);
      if (revision !== view.revision)
        return route.fulfill({
          status: 409,
          json: { error: "Stale choices." },
        });
      const json = command
        ? legalChoices(view, command, prefix, (batch) =>
            engineCall(engine, "probe", seat, revision, batch.join("\n")),
          )
        : {
            revision,
            actions: legalActions(view, (batch) =>
              engineCall(engine, "probe", seat, revision, batch.join("\n")),
            ),
          };
      return route.fulfill({ json });
    }
    if (url.pathname.endsWith("/action")) {
      const { revision, command, args } = route.request().postDataJSON();
      const result = call("action", seat, revision, actionText(command, args));
      return route.fulfill({ status: result.error ? 422 : 200, json: result });
    }
    await route.abort();
  });
  const page = await context.newPage();
  await page.goto(base + room + (debug ? "?debug=1" : ""));
  await page.getByRole("heading", { name: "Your hand" }).waitFor();
  return page;
}

async function command(page, seat, action) {
  const before = call("view", seat).revision;
  await page.locator(`[data-revision="${before}"]`).waitFor();
  const details = page.getByText("Compound action", { exact: true });
  if (!(await details.evaluate((node) => node.parentElement.open))) {
    await details.focus();
    await details.press("Enter");
  }
  const input = page.locator("input[name=action]");
  await input.fill(action);
  const response = page.waitForResponse((item) =>
    item.url().endsWith("/action"),
  );
  await input.press("Enter");
  const posted = await response;
  assert(posted.ok(), `${seat} · ${action} · ${await posted.text()}`);
  await page.locator(`[data-revision="${before + 1}"]`).waitFor();
}

async function play(name, seed, roster, victory) {
  if (name === "ROUNDS") {
    const record = join(temporary, "standard.sudo");
    execFileSync(native, ["--record", record, "standard", String(seed)], {
      input: "quit\n",
    });
    assert.deepEqual(call("restore", await readFile(record, "utf8")), {});
  } else {
    assert.deepEqual(
      call(
        "create",
        seed,
        "campus",
        "base",
        roster.length,
        "standard",
        roster.join(" "),
        0,
      ),
      {},
    );
  }
  const contexts = await Promise.all(
    roster.map((_, index) =>
      browser.newContext({
        viewport: { width: index === 0 ? 390 : 1280, height: 880 },
      }),
    ),
  );
  try {
    const pages = await Promise.all(
      contexts.map((context, index) => attach(context, index + 1, true)),
    );
    const rounds = fixtures.match(
      new RegExp(`^${name} = """([\\s\\S]*?)"""`, "m"),
    )[1];
    for (const line of rounds.trim().split("\n")) {
      const [, seat, actions] = line.match(/^(\d+) (.+)$/);
      for (const action of actions.split("|"))
        await command(pages[Number(seat) - 1], Number(seat), action);
    }
    for (const page of pages) {
      await page
        .getByRole("heading", { name: "Match complete", exact: true })
        .waitFor();
      await page
        .getByRole("heading", { name: `Microsoft wins · ${victory}` })
        .waitFor();
    }
  } finally {
    await Promise.all(contexts.map((context) => context.close()));
  }
}

async function reconnectBattle() {
  assert.deepEqual(
    call(
      "create",
      278,
      "campus",
      "base",
      4,
      "standard",
      "virus microsoft ibm worm",
      0,
      0,
    ),
    {},
  );
  for (const [seat, action] of [
    [3, "setup-ibm D3 strike"],
    [4, "setup-worm ranger F1"],
    [2, "setup-microsoft A1 A2 A1 B1"],
    [1, "setup-virus D1 Compute"],
  ])
    assert.deepEqual(
      call("action", seat, call("view", seat).revision, action),
      {},
    );
  const ibmContext = await browser.newContext({
    viewport: { width: 1440, height: 920 },
  });
  const virusContext = await browser.newContext({
    viewport: { width: 1440, height: 920 },
  });
  const bystander = await browser.newContext();
  const activation = (page, selector) => page.locator(selector).press("Enter");
  const pick = (page, value) =>
    activation(page, `[data-next-option="${value}"]`);
  const open = (page, command) =>
    activation(page, `[data-open-action="${command}"]`);
  const accept = async (page, trigger) => {
    const response = page.waitForResponse((item) =>
      item.url().endsWith("/action"),
    );
    await trigger();
    const result = await response;
    assert(result.ok(), await result.text());
  };
  const confirm = (page) =>
    accept(page, () => activation(page, "[data-submit-choice]"));
  try {
    const ibm = await attach(ibmContext, 3);
    const virus = await attach(virusContext, 1);
    const observer = await attach(bystander, 4);
    await open(ibm, "submit");
    await pick(ibm, "152");
    assert(
      await ibm
        .getByRole("complementary")
        .getByText(/you win the game if you rule three Compute nodes/i)
        .isVisible(),
    );
    await pick(ibm, "battle");
    await confirm(ibm);
    await accept(ibm, () => open(ibm, "end"));
    await open(ibm, "end");
    await confirm(ibm);
    await open(ibm, "job");
    await pick(ibm, "1");
    await pick(ibm, "D3");
    await ibm.getByRole("tab", { name: "Players" }).click();
    await ibm
      .getByRole("button", { name: /Virus/, exact: false })
      .first()
      .click();
    assert(
      await ibm
        .getByRole("heading", { name: "Virus · Public board" })
        .isVisible(),
    );
    assert(
      await ibm
        .getByText(/3 cards in hand/)
        .first()
        .isVisible(),
    );
    await ibm.getByRole("tab", { name: "Board" }).click();
    const destination = ibm.locator('[data-node="D2"]');
    assert(
      await destination.evaluate((node) =>
        node.classList.contains("legal-site"),
      ),
    );
    await destination.click();
    await pick(ibm, "3");
    await confirm(ibm);
    await open(ibm, "job");
    await pick(ibm, "1");
    await pick(ibm, "D2");
    await pick(ibm, "1");
    await confirm(ibm);
    await observer
      .getByRole("heading", { name: "Battle at D2 · Interrupt" })
      .waitFor();
    assert.equal(
      await observer.getByRole("button", { name: "Pass", exact: true }).count(),
      0,
    );
    await open(virus, "interrupt");
    await pick(virus, "2");
    await confirm(virus);
    await ibm.reload();
    await ibm
      .getByRole("heading", { name: "Battle at D2 · Counter" })
      .waitFor();
    assert(
      await ibm
        .getByText(/Battle job 1 → Battle at D2 → IBM responds/)
        .isVisible(),
    );
    assert(await ibm.getByText(/Round 1 · Turn 1/).isVisible());
    if (process.env.SUDO_UI_SCREENSHOT)
      await ibm.screenshot({ path: process.env.SUDO_UI_SCREENSHOT });
    assert.equal(
      await ibm.locator(".response-site").getAttribute("data-node"),
      "D2",
    );
    assert.equal(
      await ibm.evaluate(() =>
        document.body.innerText.split("\n").includes("null"),
      ),
      false,
    );
    await accept(ibm, () => open(ibm, "pass"));
    await ibm.getByText("Next column · Battle", { exact: true }).waitFor();
  } finally {
    await ibmContext.close();
    await virusContext.close();
    await bystander.close();
  }
}

async function denseMaps() {
  for (const [map, count, overlays] of [
    ["campus", 4, 0],
    ["partition", 2, 0],
    ["outage", 2, 7],
  ]) {
    const roster = count === 4 ? "microsoft ibm gnu virus" : "microsoft ibm";
    assert.deepEqual(
      call("create", 42, map, "base", count, "standard", roster, 0, overlays),
      {},
    );
    const context = await browser.newContext({
      viewport: { width: 1440, height: 920 },
    });
    try {
      const page = await attach(context, 1, false, (view) => {
        if (map === "campus")
          Object.assign(view.nodes[0], {
            processes: [3, 2, 4, 1],
            ruler: 3,
            slots: [
              { name: "Mainframe", owner: 2 },
              { name: "License Server", owner: 1 },
              null,
            ],
          });
        return view;
      });
      assert.equal(await page.locator(".network-map .clearing").count(), 12);
      assert(
        (await page
          .locator(".network-map canvas")
          .evaluate((canvas) => canvas.width)) > 500,
      );
      if (map === "campus") {
        const crowded = page.locator('[data-node="A1"]');
        assert.equal(await crowded.locator(".piece-mark").count(), 4);
        assert.equal(await crowded.locator(".service-mark").count(), 2);
      }
      if (map === "outage")
        assert.equal(await page.locator(".covered-site").count(), 3);
      if (map === "partition") {
        await page.locator('[data-node="6"]').click();
        assert(await page.getByText(/10 \(barrier\)/).isVisible());
        await page.locator('[data-node="7"]').click();
        assert(await page.getByText(/9 \(bridge\)/).isVisible());
      }
      await page.getByRole("button", { name: "Show node list" }).press("Enter");
      assert.equal(await page.locator(".clearing-list .clearing").count(), 12);
      const first = page.locator(".clearing-list .clearing").first();
      await first.focus();
      await page.keyboard.press("ArrowRight");
      assert(
        await page.evaluate(() =>
          document.activeElement.classList.contains("clearing"),
        ),
      );
    } finally {
      await context.close();
    }
  }
}

async function privateKeep() {
  assert.deepEqual(
    call(
      "create",
      56,
      "campus",
      "base",
      4,
      "advanced",
      "microsoft gnu worm virus",
      0,
      0,
    ),
    {},
  );
  for (const [seat, action] of [
    [1, "setup-microsoft A1 A2 A1 B1"],
    [3, "setup-worm ranger F1"],
    [4, "setup-virus D3 Compute"],
    [2, "setup-gnu"],
  ])
    assert.deepEqual(
      call("action", seat, call("view", seat).revision, action),
      {},
    );
  const owner = await browser.newContext({
    viewport: { width: 390, height: 860 },
  });
  const observer = await browser.newContext();
  try {
    const player = await attach(owner, 4);
    const other = await attach(observer, 2);
    const original = call("view", 4);
    const otherHand = call("view", 2).hand;
    await player.reload();
    await player.getByRole("button", { name: "Keep three" }).press("Enter");

    for (const card of original.hand.slice(0, 3))
      await player.locator(`[data-next-option="${card.id}"]`).press("Enter");
    const response = player.waitForResponse((item) =>
      item.url().endsWith("/action"),
    );
    await player.locator("[data-submit-choice]").press("Enter");
    assert((await response).ok());
    await other.locator(`[data-revision="${original.revision + 1}"]`).waitFor();
    assert.deepEqual(call("view", 4).hand, original.hand.slice(0, 3));
    assert.deepEqual(call("view", 2).hand, otherHand);
    assert.match(call("view", 2).log, /Seat 4 selected a starting hand/);
  } finally {
    await owner.close();
    await observer.close();
  }
}

try {
  await denseMaps();
  await privateKeep();
  await reconnectBattle();
  console.log(
    "Desktop IBM queue, legal choices, private keep-three, and battle reconnect passed.",
  );
  if (!process.env.SUDO_GUIDED_ONLY) {
    await play("ROUNDS", 42, ["microsoft", "ibm"], "Points");
    await play("THREE_SEAT_POINTS", 53, ["microsoft", "gnu", "worm"], "Points");
    await play(
      "FOUR_SEAT_MONOPOLY",
      56,
      ["microsoft", "gnu", "worm", "virus"],
      "Monopoly",
    );
    console.log("Seeded browser victories passed.");
  }
} finally {
  await browser.close();
  await rm(temporary, { recursive: true, force: true });
}
