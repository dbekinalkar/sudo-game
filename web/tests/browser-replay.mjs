import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { chromium } from "playwright-core";
import createEngine from "../dist/engine/sudo_core.mjs";
import { engineCall } from "../engine/bridge.mjs";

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

async function attach(context, seat) {
  // Intercept the regular game API to pin test seeds. Production rooms
  // generate and retain their own seed.
  await context.route("**/api/v1/rooms/**", async (route) => {
    const url = new URL(route.request().url());
    if (url.pathname.endsWith("/lobby"))
      return route.fulfill({ json: { started: true, seat, revision: 0 } });
    if (url.pathname.endsWith("/view"))
      return route.fulfill({ json: call("view", seat) });
    if (url.pathname.endsWith("/action")) {
      const { revision, command, args } = route.request().postDataJSON();
      const result = call(
        "action",
        seat,
        revision,
        [command, ...args].join(" "),
      );
      return route.fulfill({ status: result.error ? 422 : 200, json: result });
    }
    await route.abort();
  });
  const page = await context.newPage();
  await page.goto(base + room);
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
      contexts.map((context, index) => attach(context, index + 1)),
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
    [3, "submit 152 battle"],
    [3, "end"],
    [3, "end"],
    [3, "job 1 D3 D2 3"],
    [3, "target 1 job 1 D2"],
    [1, "interrupt 2"],
  ]) {
    assert.deepEqual(
      call("action", seat, call("view", seat).revision, action),
      {},
    );
  }
  const responder = await browser.newContext({
    viewport: { width: 390, height: 860 },
  });
  const bystander = await browser.newContext();
  try {
    const defender = await attach(responder, 3);
    const observer = await attach(bystander, 4);
    const before = call("view", 3);
    assert.deepEqual(before.interrupts, []);
    await observer
      .getByRole("heading", { name: /D2 · Counter · Seat 3 responds/ })
      .waitFor();
    assert.equal(
      await observer.getByRole("button", { name: "Pass", exact: true }).count(),
      0,
    );
    await defender.reload();
    await defender
      .getByRole("heading", { name: /D2 · Counter · Seat 3 responds/ })
      .waitFor();
    assert.deepEqual(call("view", 3), before);
    const pass = defender.getByRole("button", { name: "Pass", exact: true });
    await pass.focus();
    const response = defender.waitForResponse((item) =>
      item.url().endsWith("/action"),
    );
    await defender.keyboard.press("Enter");
    assert((await response).ok());
    await defender
      .locator(`[data-revision="${before.revision + 1}"]`)
      .waitFor();
  } finally {
    await responder.close();
    await bystander.close();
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
    const dialog = player.getByRole("dialog");
    for (const [index, card] of original.hand.slice(0, 3).entries())
      await dialog.locator("select").nth(index).selectOption(String(card.id));
    const response = player.waitForResponse((item) =>
      item.url().endsWith("/action"),
    );
    await dialog
      .getByRole("button", { name: "Submit", exact: true })
      .press("Enter");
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
  await privateKeep();
  await play("ROUNDS", 42, ["microsoft", "ibm"], "Points");
  await play("THREE_SEAT_POINTS", 53, ["microsoft", "gnu", "worm"], "Points");
  await play(
    "FOUR_SEAT_MONOPOLY",
    56,
    ["microsoft", "gnu", "worm", "virus"],
    "Monopoly",
  );
  await reconnectBattle();
  console.log(
    "Seeded browser victories, private keep-three, and keyboard response after battle reconnect passed.",
  );
} finally {
  await browser.close();
  await rm(temporary, { recursive: true, force: true });
}
