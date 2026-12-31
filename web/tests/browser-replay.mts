import { reachCheckpoint, trials } from "./faction-scenarios.mts";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import type { BrowserContext, Page, WebSocketRoute } from "playwright-core";
import type { EngineOperation } from "../engine/bridge.mts";
import type { ChoiceCard, ChoiceNode, ChoiceProbe, ChoiceView } from "../engine/choice-view.mts";
import type { MatchView } from "../client/view.ts";
import type { MatchResult } from "../site/results.mts";
import type { MatchProjection } from "../client/protocol.ts";
import { chromium } from "playwright-core";
import createEngine from "../dist/engine/sudo_core.mjs";
import { engineCall } from "../engine/bridge.mts";
import { actionMenu, actionText, legalChoices } from "../engine/choices.mts";

type ReplayView = ChoiceView & MatchProjection & {
  details: string;
  botnet?: { ownSupply?: number[] };
  att?: ChoiceView["att"] & { transit: boolean; lease: boolean; payments: number[] };
};

declare global {
  interface Window {
    testAnimations: number;
    testMotion: string[];
    testSounds: number;
    endedSounds: number;
    testPlaybackCount: number;
    firstPopupPosition?: boolean;
    clippedClearingOnRender?: { node?: string; margins: number[]; sized: string };
  }
}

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
const subscriptions = new Set<WebSocketRoute>();
function call(operation: EngineOperation, ...args: (number | string)[]) {
  const result = JSON.parse(engineCall(engine, operation, ...args));
  if (operation === "action" && !result.error) {
    const notice = JSON.stringify({
      v: 1, type: "changed", scope: "match", revision: Number(args[1]) + 1,
    });
    for (const socket of subscriptions) socket.send(notice);
  }
  return result;
}
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
const room = "/rooms/0123456789abcdef0123456789abcdef";
const temporary = await mkdtemp(join(tmpdir(), "sudo-browser-replay-"));

async function attach(context: BrowserContext, seat: number, debug = false, project = (view: MatchProjection) => view) {
  await context.routeWebSocket("**/events", (socket) => {
    subscriptions.add(socket);
    socket.onClose(() => { subscriptions.delete(socket); });
    socket.send(JSON.stringify({
      v: 1, type: "ready", scope: "match", seat, leaseMs: 600_000,
    }));
  });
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
        : actionMenu(view, (batch) =>
            engineCall(engine, "probe", seat, revision, batch.join("\n")),
          );
      return route.fulfill({ json });
    }
    if (url.pathname.endsWith("/action")) {
      const { revision, command, args } = route.request().postDataJSON();
      const result = call("action", seat, revision, actionText(command, args));
      return route.fulfill(result.error
        ? { status: result.stale ? 409 : 422, json: result }
        : { json: { revision: revision + 1 } });
    }
    await route.abort();
  });
  const page = await context.newPage();
  const errors: string[] = [];
  page.on("pageerror", (error) => errors.push(error.message));
  page.setDefaultTimeout(15000);
  try {
    await page.goto(base + room + (debug ? "?debug=1" : ""));
  } catch (error) {
    if (!(error instanceof Error && error.message.includes("ERR_NETWORK_CHANGED"))) throw error;
    await page.goto(base + room + (debug ? "?debug=1" : ""));
  }
  try {
    await page.locator(".match-shell[data-revision]").waitFor();
  } catch (error) {
    const status = await page
      .locator("#status")
      .textContent({ timeout: 1000 })
      .catch(() => "");
    throw new Error(
      "Match did not open for seat " +
        seat +
        " · " +
        [status, ...errors].filter(Boolean).join(" · "),
      { cause: error },
    );
  }
  return page;
}

async function command(page: Page, seat: number, action: string) {
  const before = call("view", seat).revision;
  await page.bringToFront();
  await page.locator(`[data-revision="${before}"]`).waitFor();
  const menu = page.getByRole("button", { name: /^Match menu/ });
  if (await menu.isVisible() && !(await page.locator(".map-dock").count())) {
    await menu.click();
    await page.getByRole("tab", { name: "Actions", exact: true }).click();
  }
  const details = page.getByText("Compound action", { exact: true });
  if (!(await details.evaluate((node) => (node.parentElement as HTMLDetailsElement | null)?.open))) {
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

async function guidedSamples(name: string, seed: number, roster: string[], custom: { mode: string; rounds: string; warmup?: string } | null = null) {
  if (name === "ROUNDS" || custom) {
    const record = join(temporary, name + ".sudo");
    execFileSync(
      native,
      ["--record", record, custom?.mode ?? "standard", String(seed)],
      { input: "quit\n" },
    );
    assert.deepEqual(call("restore", await readFile(record, "utf8")), {});
  } else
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
  reachCheckpoint(call, custom?.warmup);
  const reduced = name !== "abend";
  const contexts = await Promise.all(
    roster.map(() =>
      browser.newContext({
        viewport:
          name === "licenseShortage"
            ? { width: 1280, height: 800 }
            : { width: 1440, height: 920 },
        reducedMotion: reduced ? "reduce" : "no-preference",
      }),
    ),
  );
  for (const context of contexts)
    await context.addInitScript(() => {
      window.testAnimations = 0;
      const animate = Element.prototype.animate;
      Element.prototype.animate = function (...args) {
        window.testAnimations++;
        return animate.apply(this, args);
      };
    });
  const coverage = new Map();
  let checkpoint: Record<string, string | number> = { name, seed };
  try {
    const pages = await Promise.all(
      contexts.map((context, index) => attach(context, index + 1)),
    );
    const rounds =
      custom?.rounds ??
      fixtures.match(new RegExp(`^${name} = """([\\s\\S]*?)"""`, "m"))?.[1];
    assert(rounds, name);
    const limit = custom ? Infinity : roster.length * 2;
    for (const line of rounds.trim().split("\n").slice(0, limit)) {
      const step = line.match(/^(\d+) (.+)$/);
      assert(step, line);
      const [, seatText, actions] = step;
      const seat = Number(seatText);
      const page = pages[seat - 1];
      for (const action of actions.split("|")) {
        const view = call("view", seat);
        const faction = view.players[seat - 1].faction;
        checkpoint = {
          name,
          seed,
          faction,
          phase: view.phase ?? "Setup",
          step: view.step ?? "placement",
          revision: view.revision,
          action,
        };
        await page.locator(`[data-revision="${view.revision}"]`).waitFor();
        if (view.phase) {
          assert.equal(
            await page.locator(".match-shell").getAttribute("data-step"),
            view.step,
          );
          assert.equal(
            await page.locator(".phase-track [aria-current=step]").count(),
            1,
          );
        }
        assert.equal(await page.locator("input[name=action]").count(), 0);
        const [command, ...args] = action.split(" ");
        if (name === "ranger" && command === "hideout") {
          await page.getByRole("tab", { name: "Players", exact: true }).click();
          await page.getByRole("tab", { name: /Worm.*Ranger/ }).click();
          const profile = page.getByRole("heading", { name: /Worm · Ranger.*Public information/ });
          await profile.getByRole("button", { name: "Info: Hideout" }).click();
          await page.locator(":popover-open").getByText(/Exhaust one Scanner to repair three modules/).waitFor();
          await page.keyboard.press("Escape");
          await page.getByRole("tab", { name: "Board", exact: true }).click();
        }
        const control = page.locator(`[data-open-action="${command}"]`);
        await control.waitFor();
        if (
          faction === "IBM" &&
          view.phase === "Run" &&
          view.step === "compile"
        ) {
          assert(
            await page
              .getByRole("heading", { name: "Run · Compile" })
              .isVisible(),
          );
          assert(
            await page
              .getByRole("button", { name: "Pass compile", exact: true })
              .isVisible(),
          );
        }

        const direct =
          [
            "setup-gnu",
            "end",
            "pass",
            "draw",
            "scan",
            "steal",
            "retry-attack",
            "storage-hub",
          ].includes(command) &&
          !(
            command === "end" &&
            view.phase === "Run" &&
            !(faction === "IBM" && view.step === "compile")
          );
        const response = page.waitForResponse((r) =>
          r.url().endsWith("/action"),
        );
        await control.press("Enter");
        if (command === "setup-ibm" || command === "operator") {
          await page.locator(".operator-card").last().waitFor();
          assert.equal(await page.locator(".operator-card").count(), 4);
          assert(
            await page
              .getByText("Deal one extra hit when attacking.", { exact: true })
              .isVisible(),
          );
        }
        if (command === "setup-microsoft") {
          const target = page
            .locator(".network-map .clearing.legal-site")
            .first();
          await target.waitFor();
          assert.equal(
            await target.evaluate(
              (node) =>
                getComputedStyle(node, "::after").animationIterationCount,
            ),
            reduced ? "1" : "infinite",
          );
        }
        if (!direct) {
          for (const [index, arg] of args.entries()) {
            if (name === "licenseShortage") {
              if (command === "setup-microsoft" && index === 1) {
                const info = page.getByLabel("Info: License Generator", {
                  exact: true,
                });
                await info.press("Enter");
                await page
                  .getByText(/Places one license at its clearing in Init/)
                  .waitFor();
                await info.press("Escape");
                assert(
                  await info.evaluate(
                    (node) =>
                      node === document.activeElement &&
                      !node.parentElement?.querySelector(":popover-open"),
                  ),
                );
                assert.equal(call("view", seat).revision, view.revision);
              }
              if (command === "build" && index === 0) {
                const quote = view.microsoftBuild[arg];
                const quoted = page.locator(`#build-quote-${arg}`);
                await quoted.waitFor();
                assert(
                  await page.locator(".decision-content").evaluate((rail) => {
                    const { top, bottom } = rail.getBoundingClientRect();
                    return [
                      ...rail.querySelectorAll(".build-service-choice"),
                    ].every((row) => {
                      const bounds = row.getBoundingClientRect();
                      return bounds.top >= top && bounds.bottom <= bottom;
                    });
                  }),
                );
                assert.equal(
                  await quoted.innerText(),
                  `${quote.licenses} ${quote.licenses === 1 ? "license" : "licenses"} · +${quote.points} VP`,
                );
                const service =
                  arg === "license" ? "License Generator" : "Build Server";
                const info = page.getByLabel("Info: " + service, {
                  exact: true,
                });
                await info.evaluate((trigger) => {
                  trigger.addEventListener(
                    "click",
                    () => {
                      const popup =
                        trigger.parentElement?.querySelector(":popover-open");
                      const rect = popup?.getBoundingClientRect();
                      window.firstPopupPosition = Boolean(
                        rect &&
                          rect.left >= 0 &&
                          rect.right <= innerWidth &&
                          rect.top >= 0 &&
                          rect.bottom <= innerHeight,
                      );
                    },
                    { once: true },
                  );
                });
                await info.click();
                assert(await page.evaluate(() => window.firstPopupPosition));
                if (service === "Build Server") {
                  assert(
                    await page
                      .locator(":popover-open .phase-run")
                      .getByText("Run", { exact: true })
                      .isVisible(),
                  );
                }
                assert(
                  await info.evaluate((node) =>
                    (() => {
                      const popup =
                        node.parentElement?.querySelector(":popover-open");
                      if (!popup) return false;
                      const bounds = popup.getBoundingClientRect();
                      const footer = document
                        .querySelector(".action-footer")!
                        .getBoundingClientRect();
                      const content = document
                        .querySelector(".decision-content")!
                        .getBoundingClientRect();
                      return (
                        bounds.top >= 0 &&
                        bounds.bottom <= innerHeight &&
                        bounds.left >= 0 &&
                        bounds.right <=
                          document
                            .querySelector(".map-dock")!
                            .getBoundingClientRect().left &&
                        content.bottom <= footer.top &&
                        popup.contains(
                          document.elementFromPoint(
                            bounds.left + 4,
                            bounds.bottom - 4,
                          ),
                        )
                      );
                    })(),
                  ),
                );
                if (process.env.SUDO_UI_SCREENSHOT)
                  await page.screenshot({
                    path: process.env.SUDO_UI_SCREENSHOT,
                  });
                await info.press("Escape");
              }
              if (command === "build" && index === 2)
                await page.getByText(/Licenses selected · 0\/1/).waitFor();
            }
            await page.locator(`[data-next-option="${arg}"]`).press("Enter");
          }
          if (!(command === "job" && args.length === 1)) {
            const confirm = page.locator("[data-submit-choice]");
            const captions: Record<string, string> = {
              build: "Confirm build",
              job: "Confirm Run IBM job",
              "gnu-order": "Confirm GNU order",
            };
            if (captions[command])
              assert.equal(await confirm.innerText(), captions[command]);
            await confirm.press("Enter");
          }
        }
        const accepted = await response;
        assert(accepted.ok(), await accepted.text());
        await page.locator(`[data-revision="${view.revision + 1}"]`).waitFor();
        if (command === "job" && args.length === 1) {
          await page.locator(".action-scroll .abend-notice").waitFor();
          assert.match(
            await page.locator(".action-scroll .abend-notice").innerText(),
            /SYSTEM ABEND[\s\S]+lost 1 VP[\s\S]+Queue cleared/,
          );
          await page.locator('[data-open-action="operator"]').waitFor();
          await page.locator(".match-effects .abend-marker").waitFor();
          assert.match(
            await page.getByRole("status").first().textContent() ?? "",
            /SYSTEM ABEND.*lost 1 VP/,
          );
        }
        if (reduced)
          assert.equal(
            await page.evaluate(() => window.testAnimations),
            0,
            "Reduced motion should not animate a result",
          );
        const next = call("view", seat);
        if (name === "copyleft" && command === "march") {
          assert.equal(next.response.step, "Copyleft");
          assert.deepEqual(
            next.results
              .at(-1)
              .changes.filter((change: MatchResult["changes"][number]) => change.kind === "move")
              .map((change: MatchResult["changes"][number]) => change.site),
            ["A1"],
          );
        }
        if (name === "copyleft" && action === "copyleft 47") {
          assert.equal(next.response.step, "Copyleft");
          assert(
            next.results
              .at(-1)
              .changes.some(
                (change: MatchResult["changes"][number]) => change.kind === "move" && change.site === "B1",
              ),
          );
        }
        for (const node of next.nodes) {
          const before = view.nodes.find((site: ChoiceNode) => site.id === node.id);
          if (
            before.licenses === node.licenses &&
            before.adopted === node.adopted
          )
            continue;
          const clearing = page.locator(`[data-node="${node.id}"]`);
          const licenses = clearing.getByTitle(/^[0-9]+ License tokens?$/);
          assert.equal(await licenses.count(), Number(node.licenses > 0));
          if (node.licenses)
            assert.equal(
              await licenses.getAttribute("title"),
              node.licenses +
                (node.licenses === 1 ? " License token" : " License tokens"),
            );
          assert.equal(
            await clearing.getByTitle("1 Adoption token").count(),
            Number(node.adopted),
          );
        }
        const labels = coverage.get(faction) ?? new Set();
        labels.add((view.phase ?? "Setup") + "/" + (view.step ?? "placement"));
        coverage.set(faction, labels);
      }
    }
    console.log(
      JSON.stringify({
        name,
        seed,
        coverage: Object.fromEntries(
          [...coverage].map(([faction, steps]) => [faction, [...steps]]),
        ),
      }),
    );
  } catch (error) {
    console.error("PLAYTEST FAILURE", JSON.stringify(checkpoint));
    throw error;
  } finally {
    await Promise.all(contexts.map((context) => context.close()));
  }
}

async function play(name: string, seed: number, roster: string[], victory: string) {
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
    )?.[1];
    assert(rounds, name);
    for (const line of rounds.trim().split("\n")) {
      const step = line.match(/^(\d+) (.+)$/);
    assert(step, line);
    const [, seat, actions] = step;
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
  for (const context of [ibmContext, bystander])
    await context.addInitScript(() => {
      window.testMotion = [];
      window.testSounds = 0;
      window.endedSounds = 0;
      const animate = Element.prototype.animate;
      Element.prototype.animate = function (...args) {
        window.testMotion.push(...this.classList);
        return animate.apply(this, args);
      };
      const start = AudioBufferSourceNode.prototype.start;
      AudioBufferSourceNode.prototype.start = function (...args) {
        window.testSounds++;
        this.addEventListener("ended", () => window.endedSounds++, {
          once: true,
        });
        return start.apply(this, args);
      };
    });
  const activation = (page: Page, selector: string) => page.locator(selector).press("Enter");
  const pick = (page: Page, value: string) =>
    activation(page, `[data-next-option="${value}"]`);
  const open = (page: Page, command: string) =>
    activation(page, `[data-open-action="${command}"]`);
  const accept = async (page: Page, trigger: () => Promise<void>) => {
    const response = page.waitForResponse((item) =>
      item.url().endsWith("/action"),
    );
    await trigger();
    const result = await response;
    assert(result.ok(), await result.text());
  };
  const confirm = (page: Page) =>
    accept(page, () => activation(page, "[data-submit-choice]"));
  try {
    const ibm = await attach(ibmContext, 3);
    const virus = await attach(virusContext, 1);
    const observer = await attach(bystander, 4);
    const region = observer.locator('button[data-node="F1"]');
    const clearing = observer.locator('button[data-node="B1"]');
    const regionBounds = await region.boundingBox();
    const clearingBounds = await clearing.boundingBox();
    assert(regionBounds && clearingBounds);
    assert(
      regionBounds.x + regionBounds.width <= clearingBounds.x ||
        clearingBounds.x + clearingBounds.width <= regionBounds.x ||
        regionBounds.y + regionBounds.height <= clearingBounds.y ||
        clearingBounds.y + clearingBounds.height <= regionBounds.y,
    );
    await region.click();
    await clearing.click();
    const boardGeometry = () =>
      ibm.evaluate(() =>
        [".network-map", ".map-dock"].map((selector) =>
          document.querySelector(selector)!.getBoundingClientRect().toJSON(),
        ),
      );
    const boardBefore = await boardGeometry();
    await open(ibm, "submit");
    await pick(ibm, "152");
    assert.deepEqual(await boardGeometry(), boardBefore);
    assert(await ibm.locator(".job-card-preview").isVisible());
    assert.equal(await ibm.locator(".decision-grid .card-tile").count(), 0);
    await ibm.locator(".job-choices").getByRole("button", { name: "Battle", exact: true }).waitFor();
    assert.deepEqual(
      await ibm.locator(".job-choices button").allTextContents(),
      ["Recruit", "Move", "Battle", "Build"],
    );
    await pick(ibm, "battle");
    await confirm(ibm);
    await accept(ibm, () => open(ibm, "end"));
    await accept(ibm, () => open(ibm, "end"));
    await open(ibm, "job");
    await pick(ibm, "1");
    await pick(ibm, "D3");
    await ibm.locator('[data-next-option="D2"]').waitFor();
    await ibm.getByRole("tab", { name: "Turn sheet" }).press("Enter");
    await ibm.getByRole("heading", { name: "IBM turn sheet" }).waitFor();
    const help = ibm.getByLabel("Info: Run Jobs", { exact: true });
    await help.press("Enter");
    assert(
      await ibm.locator(".term-popover:popover-open")
        .getByText(/work left to right through recruit/i).isVisible(),
    );
    await help.press("Enter");
    assert(await help.evaluate((node) => node === document.activeElement));
    const sheets = ibm.getByRole("tablist", { name: "Turn sheets by faction" });
    await sheets.getByRole("tab", { name: "IBM", exact: true }).press("Home");
    assert.equal(await sheets.getByRole("tab", { name: "Virus", exact: true }).getAttribute("aria-selected"), "true");
    await ibm.getByRole("heading", { name: "Virus turn sheet" }).waitFor();
    await ibm.getByRole("tab", { name: "Players" }).click();
    const virusTab = ibm.getByRole("tab", { name: "Virus", exact: true });
    await virusTab.click();
    assert.equal(await virusTab.getAttribute("aria-selected"), "true");
    const garden = call("view", 2).virusGarden;
    const target = ibm.locator(".virus-target dd");
    assert.match(await target.nth(0).innerText(), new RegExp(garden.targetSuit));
    assert.equal(await target.nth(1).innerText(), garden.exposed ? "Exposed" : "Target");
    assert.equal(await target.nth(2).innerText(), garden.matchingClearings.join(", "));
    assert(
      await ibm
        .getByRole("heading", { name: "Virus · Public information" })
        .isVisible(),
    );
    assert(
      await ibm
        .getByText("Cards in hand", { exact: true })
        .first()
        .isVisible(),
    );
    await ibm.getByRole("tab", { name: "Board" }).click();
    assert.equal(await ibm.locator(".virus-target").count(), 0);
    const destination = ibm.locator('[data-node="D2"]');
    assert(
      await destination.evaluate((node) =>
        node.classList.contains("legal-site"),
      ),
    );
    await destination.click();
    await pick(ibm, "3");
    await ibm.getByRole("button", { name: "Settings", exact: true }).click();
    await ibm.getByRole("button", { name: "Enable game sounds" }).click();
    await ibm.waitForFunction(() => window.endedSounds === 1);
    await observer
      .locator(`[data-revision="${call("view", 4).revision}"]`)
      .waitFor();
    await confirm(ibm);
    await ibm.waitForFunction(() => window.testSounds === 2);
    assert.equal(await observer.evaluate(() => window.testSounds), 0);
    for (const page of [ibm, observer]) {
      await page
        .locator(`[data-revision="${call("view", 4).revision}"]`)
        .waitFor();
      assert(
        (await page.evaluate(() => window.testMotion)).includes("move-spark"),
        JSON.stringify(call("view", 4).results.at(-1)),
      );
      assert(
        (await page.evaluate(() => window.testMotion)).includes("route-trace"),
      );
    }
    await ibm.getByRole("tab", { name: "Turn sheet" }).click();
    await ibm.getByRole("heading", { name: "Virus turn sheet" }).waitFor();
    await ibm.getByRole("tab", { name: "Log" }).press("Enter");
    const moveLog = ibm
      .locator(".log-list li")
      .filter({ hasText: /IBM moved.*D3.*D2/ })
      .first();
    await moveLog.waitFor();
    assert.equal(
      await moveLog
        .locator(".faction-ibm")
        .first()
        .evaluate((node) => getComputedStyle(node).color),
      await ibm.evaluate(() => {
        const sample = document.createElement("span");
        sample.style.color = "var(--faction-ibm)";
        document.body.append(sample);
        const color = getComputedStyle(sample).color;
        sample.remove();
        return color;
      }),
    );
    await ibm.getByRole("tab", { name: "Board" }).press("Enter");
    await open(ibm, "job");
    await pick(ibm, "1");
    await pick(ibm, "D2");
    await pick(ibm, "1");
    await confirm(ibm);
    await observer
      .getByRole("heading", { name: "Battle at D2 · Interrupt" })
      .waitFor();
    const desktop = ibm.viewportSize();
    assert(desktop);
    await ibm.setViewportSize({ width: 320, height: 844 });
    await ibm.getByRole("button", { name: /^Match menu/ }).click();
    await ibm.getByRole("tab", { name: "Players", exact: true }).click();
    await ibm.getByRole("tab", { name: "IBM", exact: true }).press("Enter");
    const queue = ibm.locator(".queue-columns");
    for (const name of ["Complete", "Queued", "Resolving"])
      await queue.getByRole("img", { name, exact: true }).first().waitFor();
    assert(
      await queue.evaluate((element) =>
        [...element.querySelectorAll(".job-column")].every(
          (column) => column.scrollWidth <= column.clientWidth + 1,
        ),
      ),
      "Phone job markers fit inside their queue columns",
    );
    await ibm.setViewportSize(desktop);
    await ibm.getByRole("tab", { name: "Board", exact: true }).click();
    assert.equal(
      await observer.getByRole("button", { name: "Pass", exact: true }).count(),
      0,
    );
    await virus.setViewportSize({ width: 390, height: 860 });
    await virus.getByRole("button", { name: /^Match menu/ }).click();
    await virus.getByRole("tab", { name: "Actions" }).click();
    await open(virus, "interrupt");
    await pick(virus, "2");
    await confirm(virus);
    assert.equal(await virus.evaluate(() => document.documentElement.scrollWidth), 390);
    await ibm.reload();
    await ibm
      .getByRole("heading", { name: "Battle at D2 · Counter" })
      .waitFor();
    assert.deepEqual(await ibm.evaluate(() => window.testMotion), []);
    assert.equal(await ibm.evaluate(() => window.testSounds), 0);
    assert(await ibm.getByText(/Battle job 1 · IBM responds/).isVisible());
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
    await observer
      .locator(`[data-revision="${call("view", 4).revision}"]`)
      .waitFor();
    const passRequests: string[] = [];
    ibm.on("request", (request) => {
      if (request.postDataJSON()?.command === "pass")
        passRequests.push(new URL(request.url()).pathname.split("/").at(-1) ?? "");
    });
    await accept(ibm, () => open(ibm, "pass"));
    assert.deepEqual(passRequests, ["action"]);
    for (const page of [ibm, observer]) {
      await page.waitForFunction(() =>
        window.testMotion.includes("result-dice"),
      );
    }
  } finally {
    await ibmContext.close();
    await virusContext.close();
    await bystander.close();
  }
}

async function boardMarch() {
  const record = join(temporary, "board-march.sudo");
  execFileSync(native, ["--record", record, "standard", "42"], {
    input: "quit\n",
  });
  assert.deepEqual(call("restore", await readFile(record, "utf8")), {});
  reachCheckpoint(
    call,
    `
1 setup-microsoft A1 A2 A1 B1
2 setup-ibm D3 compiler
1 end
`,
  );
  const context = await browser.newContext({
    viewport: { width: 1440, height: 920 },
  });
  try {
    const page = await attach(context, 1);
    const revision = call("view", 1).revision;
    const start = page.getByRole("button", { name: "March", exact: true });
    const origin = page.locator('[data-next-option="A2"]');
    const destination = page.locator('[data-next-option="A1"]');
    const count = page.locator('[data-next-option="1"]');
    const onMap = page.locator(".board-surface [data-next-option]");
    const oneMove = page.getByRole("button", { name: "Confirm one move" });
    await start.press("Enter");
    await origin.waitFor();
    assert.equal(
      await page.locator(".action-scroll [data-next-option]").count(),
      0,
    );
    assert.equal(
      await origin.evaluate(
        (node) => getComputedStyle(node, "::after").animationName,
      ),
      "action-ripple",
    );
    assert(
      await origin.evaluate((node) => node.closest(".board-surface") !== null),
    );
    const ringStarts = () =>
      page.locator(".match-shell").evaluate((shell) =>
        shell
          .getAnimations({ subtree: true })
          .filter((animation) => animation instanceof CSSAnimation && animation.animationName === "action-ripple")
          .map((animation) => animation.startTime),
      );
    const firstRings = await ringStarts();
    assert(firstRings.length > 1, "Multiple legal clearings ripple");
    assert(
      firstRings.every((time) => time === 0),
      "Rings share a clock",
    );
    await origin.press("Enter");
    await destination.waitFor();
    const selectedOrigin = page.locator('[data-node="A2"]');
    assert.equal(
      await selectedOrigin.evaluate(
        (node) => getComputedStyle(node, "::after").borderTopStyle,
      ),
      "double",
    );
    const retired = page
      .locator('.board-surface [data-choice-state="unavailable"]')
      .first();
    await retired.waitFor();
    assert.deepEqual(
      await retired.evaluate((node) => {
        const ring = getComputedStyle(node, "::after");
        return [
          ring.borderTopStyle,
          ring.borderTopWidth,
          node.hasAttribute("data-next-option"),
        ];
      }),
      ["dashed", "3px", false],
    );
    assert(
      (await ringStarts()).every((time) => time === 0),
      "Rings stay in phase after a choice",
    );
    await destination.click();
    await count.press("Enter");
    await page.locator(".match-effects .move-spark").waitFor();
    assert.equal(
      await onMap.count(),
      0,
      "Second-leg choices wait for the preview",
    );
    await page.locator("[data-submit-choice]").waitFor();
    assert.equal(
      await oneMove.evaluate(
        (node) => getComputedStyle(node, "::after").animationName,
      ),
      "action-ripple",
    );
    await destination.waitFor();
    assert.deepEqual(
      await destination.evaluate((node) => [
        getComputedStyle(node, "::after").borderTopStyle,
        getComputedStyle(node, "::before").animationName,
      ]),
      ["double", "action-ripple"],
      "A selected origin for the second leg is still selectable",
    );
    assert.equal(call("view", 1).revision, revision, "Preview is seat-local");
    const a1 = call("view", 1).nodes.find((node: ChoiceNode) => node.id === "A1");
    assert(
      await page
        .locator('[data-node="A1"]')
        .getByTitle(`Microsoft · ${a1.processes[0] + 1} processes`)
        .isVisible(),
    );

    await page
      .getByRole("button", { name: "Back", exact: true })
      .press("Enter");
    await count.waitFor();
    assert.equal(await page.locator(".march-preview").count(), 0);
    await page
      .getByRole("button", { name: "Cancel", exact: true })
      .press("Enter");
    await start.waitFor();
    assert.equal(await onMap.count(), 0);

    await page.emulateMedia({ reducedMotion: "reduce" });
    await start.press("Enter");
    await origin.waitFor();
    assert.equal(
      await origin.evaluate(
        (node) => getComputedStyle(node, "::after").animationName,
      ),
      "none",
    );
    await origin.click();
    await destination.press("Enter");
    await count.press("Enter");
    await page.locator("[data-submit-choice]").waitFor();
    assert.equal(await page.locator(".match-effects .move-spark").count(), 0);
    const response = page.waitForResponse(
      (item) => item.url().endsWith("/action") && item.ok(),
    );
    await oneMove.press("Enter");
    await response;
    await page.locator(`[data-revision="${revision + 1}"]`).waitFor();
    const result = call("view", 1).results.at(-1);
    assert.equal(
      result.changes.filter((change: MatchResult["changes"][number]) => change.kind === "move").length,
      1,
    );
    await start.press("Enter");
    await destination.press("Enter");
    await origin.press("Enter");
    await count.press("Enter");
    await page.locator("[data-submit-choice]").waitFor();
    await origin.press("Enter");
    await destination.press("Enter");
    await count.press("Enter");
    const paired = page.waitForResponse(
      (item) => item.url().endsWith("/action") && item.ok(),
    );
    await page
      .getByRole("button", { name: "Confirm both moves" })
      .press("Enter");
    await paired;
    await page.locator(`[data-revision="${revision + 2}"]`).waitFor();
    assert.deepEqual(
      call("view", 1)
        .results.at(-1)
        .changes.filter((change: MatchResult["changes"][number]) => change.kind === "move")
        .map((change: MatchResult["changes"][number]) => change.site),
      ["A2", "A1"],
    );
  } finally {
    await context.close();
  }
}

async function denseMaps() {
  for (const [map, width, height, count] of [
    "campus",
    "backbone",
    "switchboard",
    "firewall",
    "partition",
    "outage",
  ].flatMap((map) =>
    [
      [1280, 800],
      [1366, 768],
      [1440, 920],
    ].map(([width, height], index) => [map, width, height, index + 2] as const),
  )) {
    const overlays = map === "outage" ? 7 : 0;
    const roster = ["microsoft", "ibm", "gnu", "virus"]
      .slice(0, count)
      .join(" ");
    assert.deepEqual(
      call("create", 42, map, "base", count, "standard", roster, 0, overlays),
      {},
    );
    const context = await browser.newContext({
      viewport: { width, height },
    });
    try {
      await context.addInitScript(() => {
        const observer = new MutationObserver(() => {
          const graph = document.querySelector<HTMLElement>(".network-map");
          if (!graph) return;
          const area = graph.getBoundingClientRect();
          for (const node of graph.querySelectorAll<HTMLElement>(".clearing")) {
            const box = node.getBoundingClientRect();
            if (
              box.left < area.left + 7 ||
              box.right > area.right - 7 ||
              box.top < area.top + 7 ||
              box.bottom > area.bottom - 7
            ) {
              window.clippedClearingOnRender ??= {
                node: node.dataset.node,
                margins: [
                  box.left - area.left,
                  area.right - box.right,
                  box.top - area.top,
                  area.bottom - box.bottom,
                ],
                sized: node.style.getPropertyValue("--edge-y"),
              };
            }
          }
        });
        window.addEventListener("DOMContentLoaded", () =>
          observer.observe(document.getElementById("app")!, {
            childList: true,
            subtree: true,
          }),
        );
      });
      const page = await attach(context, 1, false, (view) => {
        if (map === "campus" && count === 4) {
          const edge = view.nodes.find((node) => node.id === "B4");
          assert(edge);
          Object.assign(edge, {
            processes: [31, 19, 12, 23],
            ruler: 3,
            headquarters: true,
            tokens: [{ name: "Microsoft HQ token", faction: "Microsoft" }],
            slots: [
              { name: "Mainframe", owner: 2 },
              { name: "Deployment Server", owner: 1 },
              { name: "Infected Host", owner: 4 },
            ],
            landmarks: ["Compute Hub"],
          });
        }
        return view;
      });
      assert.equal(await page.locator(".network-map .clearing").count(), 12);
      const projected: MatchProjection = call("view", 1);
      assert.equal(projected.players.length, count);
      const actual = await page.locator(".network-map").evaluate((graph) => ({
        links: (graph as HTMLElement & { routeLinks?: MatchProjection["links"] }).routeLinks,
        clearings: [...graph.querySelectorAll<HTMLElement>(".clearing")].map((node) => ({
          name: node.dataset.node,
          label: node.getAttribute("aria-label"),
        })),
      }));
      assert.deepEqual(actual.links, projected.links);
      assert.deepEqual(
        actual.clearings.map(({ name }) => name),
        projected.nodes.map(({ id }) => id),
      );
      for (const { name, label } of actual.clearings) {
        const node = projected.nodes.find(({ id }) => id === name);
        assert(node && label?.startsWith(name + " " + node.suit), label ?? name);
      }
      assert.equal(
        await page.evaluate(() =>
          JSON.stringify(window.clippedClearingOnRender ?? null),
        ),
        "null",
        `${map} ${width}×${height} clipping`,
      );
      const board = await page.locator(".board-workspace").boundingBox();
      assert(
        board && board.y + board.height <= height,
        `${map} board fits at ${width}px`,
      );
      assert.equal(
        await page.getByRole("button", { name: "Show control" }).count(),
        0,
      );
      assert(
        (await page
          .locator(".network-map canvas")
          .evaluate((canvas) => (canvas as HTMLCanvasElement).width)) > 500,
      );
      await page.waitForFunction(() => {
        const graph = document.querySelector<HTMLElement>(".network-map");
        if (!graph) return false;
        const bounds = graph.getBoundingClientRect();
        return [...graph.querySelectorAll<HTMLElement>(".clearing")].every((node) => {
          const box = node.getBoundingClientRect();
          return (
            box.left >= bounds.left + 7 &&
            box.right <= bounds.right - 7 &&
            box.top >= bounds.top + 7 &&
            box.bottom <= bounds.bottom - 7
          );
        });
      });
      const routes: ChoiceView["links"] = call("view", 1).links;
      const crossing = await page.evaluate(async (links) => {
        const routesUrl = "/routes.mjs";
        const { routeBetween, crossesBox }: typeof import("../site/routes.mts") = await import(routesUrl);
        const boxes = new Map(
          [...document.querySelectorAll<HTMLElement>(".network-map [data-node]")].map(
            (node) => [node.dataset.node, node.getBoundingClientRect()],
          ),
        );
        return links.filter(({ from, to }) => {
          const obstacles = [...boxes]
            .filter(([id]) => id !== from && id !== to)
            .map(([, box]) => box);
          const path = routeBetween(boxes.get(from)!, boxes.get(to)!, obstacles);
          return (
            !path.length ||
            path.some(
              (point, i) =>
                i &&
                obstacles.some((box) => crossesBox(path[i - 1], point, box)),
            )
          );
        });
      }, routes);
      assert.deepEqual(crossing, [], `${map} route clearance`);
      if (map === "campus" && count === 4) {
        const crowded = page.locator('[data-node="B4"]');
        assert.equal(await crowded.locator(".piece-mark").count(), 4);
        assert.equal(await crowded.locator(".occupied-slot").count(), 3);
        assert(
          await crowded
            .locator(".token-row")
            .getByTitle("1 Microsoft HQ token")
            .isVisible(),
        );
        assert(await crowded.getByTitle("Compute Hub").isVisible());
      }
      if (map === "outage")
        assert.equal(await page.locator(".covered-site").count(), 3);
      if (map === "partition") {
        await page
          .getByRole("button", { name: "Info: Clearing 6", exact: true })
          .click();
        assert(await page.getByText(/10 \(barrier\)/).isVisible());
        await page
          .getByRole("button", { name: "Info: Clearing 7", exact: true })
          .click();
        assert(await page.getByText(/9 \(bridge\)/).isVisible());
      }
      await page.getByRole("button", { name: "Show node list" }).press("Enter");
      assert.equal(await page.locator(".clearing-list .clearing").count(), 12);
      const first = page.locator(".clearing-list .clearing").first();
      await first.focus();
      await page.keyboard.press("ArrowRight");
      assert(
        await page.evaluate(() =>
          document.activeElement?.classList.contains("clearing"),
        ),
      );
    } finally {
      await context.close();
    }
  }
}

async function feedbackControls() {
  assert.deepEqual(
    call("create", 42, "campus", "base", 2, "standard", "microsoft ibm", 0, 0),
    {},
  );
  const context = await browser.newContext({
    viewport: { width: 1440, height: 920 },
    reducedMotion: "reduce",
  });
  await context.addInitScript(() => {
    window.testPlaybackCount = 0;
    const start = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      window.testPlaybackCount++;
      return start.apply(this, args);
    };
  });
  try {
    const page = await attach(context, 1);
    assert.equal(await page.evaluate(() => window.testPlaybackCount), 0);
    await page.getByRole("button", { name: "Settings", exact: true }).click();
    await page.getByRole("button", { name: "Enable game sounds" }).click();
    await page.getByRole("button", { name: "Mute game sounds" }).waitFor();
    assert.equal(await page.evaluate(() => window.testPlaybackCount), 1);
    await page.getByLabel("Effects volume").fill("14");
    await page.getByLabel("Motion", { exact: true }).selectOption("reduced");
    await page.reload();
    await page.getByRole("button", { name: "Settings", exact: true }).click();
    assert.equal(await page.evaluate(() => window.testPlaybackCount), 0);
    assert.equal(await page.getByLabel("Effects volume").inputValue(), "14");
    assert.equal(
      await page.getByLabel("Motion", { exact: true }).inputValue(),
      "reduced",
    );
    await page.getByRole("button", { name: "Mute game sounds" }).click();
    await page.getByRole("button", { name: "Enable game sounds" }).waitFor();
  } finally {
    await context.close();
  }
}

async function matchInformation() {
  const record = join(temporary, "information.sudo");
  execFileSync(native, ["--record", record, "standard", "42"], {
    input: "quit\n",
  });
  assert.deepEqual(call("restore", await readFile(record, "utf8")), {});
  for (const [seat, action] of [
    [1, "setup-microsoft A1 A2 A1 B1"],
    [2, "setup-ibm D3 compiler"],
    [1, "end"],
  ]) {
    assert.deepEqual(
      call("action", seat, call("view", seat).revision, action),
      {},
    );
  }
  const context = await browser.newContext({
    viewport: { width: 1366, height: 768 },
  });
  try {
    const owner = await attach(context, 1);
    const before = call("view", 1);
    const graph = owner.locator(".network-map");
    const hq = before.nodes.find(({ headquarters }: ChoiceNode) => headquarters);
    assert.deepEqual(hq.tokens, [
      { name: "Microsoft HQ token", faction: "Microsoft" },
    ]);
    const hqNode = graph.locator(`[data-node="${hq.id}"]`);
    assert.equal(
      await hqNode.locator(".occupied-slot").count(),
      hq.slots.filter(Boolean).length,
    );
    assert.equal(
      await hqNode.locator(".expansion-slot").count(),
      hq.slots.length,
    );
    assert(
      await hqNode
        .locator(".token-row")
        .getByTitle("1 Microsoft HQ token")
        .isVisible(),
    );
    const slot = hqNode.locator(".occupied-slot");
    const marker = hqNode.getByTitle("1 Microsoft HQ token");
    assert.equal(
      await slot.evaluate((node) => getComputedStyle(node).borderRadius),
      "0px",
    );
    assert.notEqual(
      await marker.evaluate((node) => getComputedStyle(node).borderRadius),
      "0px",
    );
    const openSlot = graph
      .locator(".expansion-slot:not(.occupied-slot)")
      .first();
    assert(await openSlot.isVisible());
    assert.equal(await openSlot.textContent(), "");
    const hqIcon = marker.locator(".game-icon");
    assert.equal(await hqIcon.getAttribute("aria-hidden"), "true");
    const licenseIcon = graph
      .getByTitle("1 License token")
      .locator(".game-icon");
    const iconSource = (node: Element) => getComputedStyle(node, "::before").maskImage;
    assert.match(
      await hqIcon.evaluate(iconSource),
      /icons\/tokens\/microsoft-hq-token\.svg/,
    );
    assert.match(
      await licenseIcon.evaluate(iconSource),
      /icons\/tokens\/license-token\.svg/,
    );
    for (const [name, file] of [
      ["Build Server", "build-server.svg"],
      ["Mainframe", "mainframe.svg"],
      ["Abandoned host", "abandoned-host.svg"],
    ]) {
      const service = graph
        .getByTitle(new RegExp("Expansion slot .*" + name))
        .first();
      const icon = service.locator(".game-icon");
      assert(await icon.isVisible());
      assert(
        (await icon.evaluate(iconSource)).includes("/icons/buildings/" + file),
      );
    }
    assert.equal(await openSlot.locator(".game-icon").count(), 0);
    const scoreIcons = await owner
      .locator(".match-scores .game-icon")
      .evaluateAll((icons) =>
        icons.map((icon) => getComputedStyle(icon, "::before").maskImage),
      );
    assert.equal(new Set(scoreIcons).size, before.players.length);
    assert.match(
      await hqNode.getAttribute("aria-label") ?? "",
      /1 of 1 expansion slots occupied.*Tokens include 1 Microsoft HQ token/,
    );
    await owner
      .getByRole("button", { name: "Info: Clearing " + hq.id })
      .press("Enter");
    const info = owner.locator(":popover-open");
    assert(
      await info.getByRole("heading", { name: "Expansion slots" }).isVisible(),
    );
    assert(
      await info
        .getByRole("heading", { name: "Tokens and markers" })
        .isVisible(),
    );
    const buildIcon = info
      .locator("summary")
      .filter({ hasText: "Build Server" })
      .locator(".game-icon");
    assert.match(
      await buildIcon.evaluate(iconSource),
      /icons\/buildings\/build-server\.svg/,
    );
    await owner.keyboard.press("Escape");
    await owner.getByRole("button", { name: "Show node list" }).click();
    assert(
      await owner
        .locator(".clearing-list .token-row")
        .getByTitle("1 Microsoft HQ token")
        .isVisible(),
    );
    await owner.getByRole("button", { name: "Show map", exact: true }).click();
    assert.equal(await owner.locator(".dock-detail").count(), 0);
    await graph.locator('[data-node="A2"]').click();
    assert.equal(await graph.locator('[data-node="A2"]').getAttribute("data-choice-state"), null);
    assert.equal(
      await graph.locator('[data-node="A2"]').getAttribute("aria-pressed"),
      "true",
    );
    await graph.click({ position: { x: 4, y: 4 } });
    assert.equal(
      await graph.locator('[data-node="A2"]').getAttribute("aria-pressed"),
      "false",
    );
    assert.equal(
      await owner.locator(".phase-track .phase-separator").count(),
      2,
    );
    assert.equal(
      await owner.locator(".phase-track .current-phase").textContent(),
      "Run",
    );
    assert(
      await graph
        .locator('[data-node="A2"]')
        .getByTitle("1 License token")
        .isVisible(),
    );
    assert.deepEqual(before.moduleMarket, call("view", 2).moduleMarket);
    assert.deepEqual(before.microsoftTracks, call("view", 2).microsoftTracks);
    assert.equal(
      before.microsoftTracks.server.filter((slot: { placed: boolean }) => slot.placed).length,
      1,
    );
    assert.equal(
      before.microsoftTracks.update.filter((slot: { draws: number }) => slot.draws).length,
      2,
    );
    const battle = owner.getByRole("button", { name: "Battle", exact: true });
    await battle.waitFor();
    assert(await battle.isDisabled());
    const rail = await owner.locator(".map-dock").boundingBox();
    const hand = owner.locator(".hand-peek-card");
    assert.equal(await hand.count(), before.hand.length);
    assert(
      await hand
        .first()
        .evaluate(
          (card) =>
            card.querySelector("strong")!.getBoundingClientRect().bottom <=
            card.parentElement!.getBoundingClientRect().bottom,
        ),
    );
    await hand.first().focus();
    await owner.keyboard.press("Enter");
    assert(
      await owner
        .locator(`[data-card="${before.hand[0].id}"]`)
        .evaluate((tile) => tile === document.activeElement),
    );
    assert.equal(
      await owner.getByText("Compile cost", { exact: true }).count(),
      before.hand.length,
    );
    for (const tab of [
      "Turn sheet",
      "Players",
      "Modules",
      "Log",
      "Help",
      "Board",
    ]) {
      await owner.getByRole("tab", { name: tab, exact: true }).click();
      assert.deepEqual(await owner.locator(".map-dock").boundingBox(), rail);
      assert(await battle.isDisabled());
    }
    await owner.getByRole("tab", { name: "Players" }).click();
    await owner.locator('[data-rival="1"]').click();
    assert.equal(await owner.locator(".service-track li").count(), 18);
    assert.equal(
      await owner.locator(".service-track .service-placed").count(),
      3,
    );
    assert.equal(await owner.locator(".module-grid").count(), 0);
    assert.equal(
      await owner.getByText("No public effects in play.").count(),
      0,
    );
    await owner.getByRole("tab", { name: "Modules" }).click();
    const market: NonNullable<MatchView["moduleMarket"]> = before.moduleMarket;
    const copies = market.reduce((count, module) => count + module.available, 0);
    assert.equal(await owner.locator(".module-tile").count(), copies);
  } finally {
    await context.close();
  }
}

async function handExtremes() {
  assert.deepEqual(
    call("create", 42, "campus", "base", 2, "standard", "microsoft ibm", 0),
    {},
  );
  for (const count of [0, 16]) {
    const context = await browser.newContext({
      // The CSS viewport of a 1440×920 display at 125% zoom.
      viewport: { width: 1152, height: 736 },
      deviceScaleFactor: 1.25,
      reducedMotion: "reduce",
    });
    try {
      const page = await attach(context, 1, false, (view) => ({
        ...view,
        hand: Array.from({ length: count }, (_, index) => ({
          ...view.hand[index % view.hand.length],
          id: index + 1000,
        })),
      }));
      const strip = page.locator(".hand-peek");
      assert.equal(await strip.getByRole("button").count(), count);
      const last = strip.getByRole("button").last();
      if (count) {
        assert.equal(
          await last.evaluate(
            (node) => getComputedStyle(node).transitionDuration,
          ),
          "0s",
        );
        await last.focus();
        await page.keyboard.press("Enter");
        assert.equal(
          await page.locator(".card-tile:focus").getAttribute("data-card"),
          "1015",
        );
      } else {
        assert(await strip.getByText("Empty", { exact: true }).isVisible());
      }
      assert.equal(
        await page.evaluate(() => document.documentElement.scrollWidth),
        1152,
      );
    } finally {
      await context.close();
    }
  }
}

async function serviceTrackLoss() {
  assert.deepEqual(
    call("create", 5, "campus", "base", 2, "standard", "microsoft virus", 0),
    {},
  );
  const initial = engineCall(engine, "save");
  const turns: [number, string][] = [
    [1, "end|end|end"],
    [2, "end|store 9|end|end|end"],
    [1, "end|end|end"],
    [2, "end|store 9|end|end|end"],
    [1, "end|end"],
  ];
  const play = (seat: number, action: string) =>
    assert.deepEqual(
      call("action", seat, call("view", seat).revision, action),
      {},
    );
  const place = (target: string) => {
    play(1, "setup-microsoft A1 A1 A2 B1");
    assert.equal(call("view", 1).virusGarden, undefined);
    play(2, "setup-virus D3 " + target);
  };
  const playTurns = (rows: readonly (readonly [number, string])[]) => {
    for (const [seat, actions] of rows)
      for (const action of actions.split("|")) play(seat, action);
  };
  place("Compute");
  const context = await browser.newContext();
  try {
    const page = await attach(context, 2);
    await page.getByRole("tab", { name: "Players" }).click();
    await page.getByRole("tab", { name: "Virus", exact: true }).click();
    const target = page.locator(".virus-target dd");
    assert.match(await target.nth(0).innerText(), /Compute/);
    assert.equal(await target.nth(1).innerText(), "Target");
    playTurns(turns.slice(0, 1));
    await page.locator(`.match-shell[data-revision="${call("view", 2).revision}"]`).waitFor();
    assert.equal(await target.nth(1).innerText(), "Exposed");
    playTurns(turns.slice(1));
    play(1, "discard 5");
    play(1, "end");
    const updated = call("view", 2);
    await page.locator(`.match-shell[data-revision="${updated.revision}"]`).waitFor();
    assert.equal(updated.virusGarden.targetSuit, "Storage");
    assert.match(await target.nth(0).innerText(), new RegExp(updated.virusGarden.targetSuit));
    assert.equal(await target.nth(1).innerText(), "Target");
    assert.equal(await target.nth(2).innerText(), updated.virusGarden.matchingClearings.join(", "));

    // Replay the original Root discard to keep the suit Exposed for Replace.
    assert.deepEqual(call("restore", initial), {});
    place("Storage");
    playTurns(turns);
    play(1, "discard 15");
    play(1, "end");
    assert.equal(call("view", 1).microsoftTracks.server[0].placed, true);
    play(2, "replace A2 1");
    const lost = call("view", 1).microsoftTracks.server[0];
    assert.deepEqual(lost, { placed: false, points: 0, draws: 0 });
    assert.deepEqual(call("view", 2).microsoftTracks.server[0], lost);
    await page.locator(`.match-shell[data-revision="${call("view", 2).revision}"]`).waitFor();
    await page.getByRole("tab", { name: "Microsoft", exact: true }).click();
    const server = page
      .locator(".service-track")
      .filter({ hasText: "Build Server" });
    assert.equal(await server.locator(".service-placed").count(), 0);
    assert.match(
      await server.locator("li").first().innerText(),
      /Available.*\+0 VP/s,
    );
  } finally {
    await context.close();
  }
}

async function moduleOwnership() {
  assert.deepEqual(
    call("create", 28, "campus", "base", 2, "standard", "microsoft worm", 0),
    {},
  );
  const compiler = (seat: number) =>
    call("view", seat).moduleMarket.find(({ name }: { name: string }) => name === "Compiler");
  const play = (seat: number, text: string) =>
    assert.deepEqual(
      call("action", seat, call("view", seat).revision, text),
      {},
    );
  play(1, "setup-microsoft A1 A2 A1 B1");
  play(2, "setup-worm thief F2");
  play(1, "end");
  assert.equal(compiler(1).available, 1);
  play(1, "compile 7 A1");
  assert.deepEqual(compiler(2), {
    name: "Compiler",
    available: 0,
    owners: [1, 0],
    wormInventory: 0,
    wormInventories: [0, 0],
  });
  play(1, "end");
  play(1, "end");
  play(2, "hop B3");
  play(2, "end");
  play(2, "aid 1 23 4");
  const transferred = {
    name: "Compiler",
    available: 0,
    owners: [0, 0],
    wormInventory: 1,
    wormInventories: [0, 1],
  };
  assert.deepEqual(compiler(1), transferred);
  assert.deepEqual(compiler(2), transferred);

  const context = await browser.newContext();
  try {
    const page = await attach(context, 1);
    await page.reload();
    await page.getByRole("tab", { name: "Modules" }).click();
    const compilerTile = page.locator('.module-tile[data-module="Compiler"]');
    assert.equal(await compilerTile.count(), 1);
    assert.equal(await compilerTile.getAttribute("data-owner"), "Worm");
    const compilerInfo = compilerTile.getByRole("button", { name: "Info: Compiler" });
    await compilerInfo.click();
    const info = page.locator(":popover-open");
    await info.getByText(/repair a damaged module/).waitFor();
    await info.getByText("Worm · Thief", { exact: true }).waitFor();
    const beforeUpdate = await compilerInfo.boundingBox();
    play(2, "end");
    const nextRevision = call("view", 1).revision;
    await page.locator(`.match-shell[data-revision="${nextRevision}"]`).waitFor();
    await info.getByText("Worm · Thief", { exact: true }).waitFor();
    assert.deepEqual(await compilerInfo.boundingBox(), beforeUpdate);
    await page.keyboard.press("Escape");
    assert(await compilerInfo.evaluate((element) => element === document.activeElement));
    const starterTiles = page.getByRole("heading", { name: "Worm starting modules" })
      .locator("..")
      .locator('.module-tile[data-owner="Worm"]');
    assert.equal(await starterTiles.count(), call("view", 1).worms[1].modules.filter((module: { starting: boolean }) => module.starting).length);
    assert(await starterTiles.count());
    await page.getByRole("tab", { name: "Players" }).click();
    await page.getByRole("heading", { name: /Worm · Thief.*Public information/ }).waitFor();
    await page.getByRole("heading", { name: "Shared Subroutines" }).waitFor();
    const worm: NonNullable<NonNullable<MatchView["worms"]>[number]> = call("view", 1).worms[1];
    const market = worm.market ?? [];
    const moduleTiles = page.locator(".rack-module");
    assert.equal(await moduleTiles.count(), worm.modules.length);
    for (const [state, mark] of [["ready", "✓"], ["exhausted", "×"], ["damaged", "!"]]) {
      const tiles = page.locator(`.rack-module[data-module-state="${state}"]`);
      const expected = worm.modules.filter((module) =>
        (module.damaged ? "damaged" : module.ready ? "ready" : "exhausted") === state);
      assert.equal(await tiles.count(), expected.length);
      assert((await tiles.locator(".module-status").allTextContents()).every((text) => text === mark));
    }
    assert(await page.locator('.rack-module[data-module-state="exhausted"]').count());
    const subroutines = page.locator(".subroutine-tile");
    assert.equal(await subroutines.count(), market.length);
    for (const [index, subroutine] of market.entries()) {
      const cost = subroutines.nth(index).getByRole("list", { name: "Module cost" });
      const icons = await cost.locator(".game-icon").evaluateAll((items) =>
        items.map((icon) => getComputedStyle(icon, "::before").maskImage),
      );
      assert.equal(icons.length, subroutine.cost.length);
      for (const [slot, module] of subroutine.cost.entries())
        assert(icons[slot].includes(`/icons/modules/${module.toLowerCase().replaceAll(" ", "-")}.svg`));
    }
    await page.setViewportSize({ width: 390, height: 844 });
    const squareModules = await moduleTiles.evaluateAll((tiles) =>
      tiles.every((tile) => Math.abs((tile as HTMLElement).offsetHeight - (tile as HTMLElement).offsetWidth) <= 1),
    );
    assert(squareModules);
    const racks = await page.locator(".module-rack").evaluateAll((lists) =>
      lists.map((list) => list.getBoundingClientRect().height),
    );
    assert.equal(racks.length, 5);
    assert(racks.every((height) => height === racks[0]), "All Worm trays share a height");
    assert.equal(await page.locator(".trust-track").count(), 1);
    await page.setViewportSize({ width: 1280, height: 800 });
    await page.getByRole("tab", { name: "Hand" }).click();
    assert.equal(
      await page.locator("[data-card]").count(),
      call("view", 1).hand.length,
    );
  } finally {
    await context.close();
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
    for (const [index, card] of original.hand.slice(0, 3).entries()) {
      if (index)
        await player.locator("#phone-hand").press("ArrowRight");
      await player.locator(`#keep-card-${card.id}`).press("Enter");
    }
    const response = player.waitForResponse((item) =>
      item.url().endsWith("/action"),
    );
    await player.getByRole("button", { name: "Confirm starting hand" }).press("Enter");
    assert((await response).ok());
    await other.locator(`[data-revision="${original.revision + 1}"]`).waitFor();
    assert.deepEqual(call("view", 4).hand, original.hand.slice(0, 3));
    assert.deepEqual(call("view", 2).hand, otherHand);
    assert.match(call("view", 2).log, /Seat 4 selected a starting hand/);
    await other.getByRole("tab", { name: "Log" }).press("Enter");
    await other
      .locator(".log-list")
      .getByText(/Seat 4 selected a starting hand/)
      .waitFor();
  } finally {
    await owner.close();
    await observer.close();
  }
}

async function replayExpansion(
  { name, seats, initial, actions }: { name: string; seats: number; initial: string; actions: [number, string][] },
  checks: (views: ReplayView[]) => void = () => {},
) {
  assert.deepEqual(call("restore", initial), {}, name);
  const contexts = await Promise.all(
    Array.from({ length: seats }, (_, i) =>
      browser.newContext({
        viewport: [
          { width: 1280, height: 800 },
          { width: 1366, height: 768 },
          { width: 1440, height: 920 },
          { width: 1280, height: 800 },
        ][i % 4],
      }),
    ),
  );
  const record = join(temporary, name + ".sudo");
  const nativeActions = actions
    .map(([seat, command]) => "seat " + seat + "\n" + command)
    .join("\n");
  const windows: string[] = [];
  try {
    await writeFile(record, initial);
    const nativeResult = execFileSync(native, ["--record", record, "local"], {
      input:
        nativeActions +
        "\n" +
        Array.from(
          { length: seats },
          (_, i) => "seat " + (i + 1) + "\nlog",
        ).join("\n") +
        "\nquit\n",
      encoding: "utf8",
      maxBuffer: 4 * 1024 * 1024,
    });
    const pages: Page[] = [];
    for (const [i, context] of contexts.entries())
      pages.push(await attach(context, i + 1));
    for (const page of pages)
      page.on("pageerror", (error) => windows.push(error.message));
    for (const [seat, action] of actions) {
      const [command, ...args] = action.split(" ");
      const page = pages[seat - 1];
      await page.bringToFront();
      const view = call("view", seat);
      await page
        .locator(`.match-shell[data-revision="${view.revision}"]`)
        .waitFor();
      if (command === "host" || command === "worm-damage") {
        for (const [index, observer] of pages.entries()) {
          if (index === seat - 1) continue;
          const observed = call("view", index + 1);
          assert.equal(observed.hostOptions, undefined);
          assert(!observed.details.includes("Host choices at"));
          await observer
            .locator(`.match-shell[data-revision="${view.revision}"]`)
            .waitFor();
          assert.equal(
            await observer
              .locator(
                `[data-open-action="${command}"]:enabled, [data-next-option]`,
              )
              .count(),
            0,
          );
        }
      }
      if (command === "keep") {
        const hand = page.getByRole("heading", { name: "Keep three starting cards" });
        await hand.waitFor();
        for (const card of args)
          await page.locator(`#keep-card-${card}`).press("Enter");
        const accepted = page.waitForResponse((item) => item.url().endsWith("/action"));
        await page.getByRole("button", { name: "Confirm starting hand" }).press("Enter");
        assert((await accepted).ok(), `${name} · ${seat} · ${action}`);
        await page.locator(`.match-shell[data-revision="${view.revision + 1}"]`).waitFor();
        continue;
      }
      const selectedOption = command === "spacex" ? `[data-open-option="${args[0]}"]` : "";
      const control = page.locator(`[data-open-action="${command}"]${selectedOption}:enabled`);
      if (
        command === "end" &&
        name === "botnet" &&
        view.players[seat - 1].faction === "Botnet" &&
        view.phase === "Init" &&
        !view.response
      ) {
        if (view.botnet.step === 0)
          await control.getByText("Begin Flip", { exact: true }).waitFor();
        if (view.botnet.step === 1)
          await control.getByText("Begin Recruit", { exact: true }).waitFor();
      }
      const preselected = await control.getAttribute("data-open-option").catch(async (cause) => {
        const rail = await page.locator(".action-scroll").innerText();
        throw new Error(`${action} at revision ${view.revision}. ${rail}`, { cause });
      });
      if (name === "spacex" && command === "spacex" && args[0] === "deploy") {
        await page.getByRole("button", { name: "Deploy", exact: true }).waitFor();
        await page.getByRole("button", { name: "Escalate", exact: true }).waitFor();
      }
      if (name === "spacex" && command === "end" && !view.response &&
          view.players[seat - 1].faction === "SpaceX") {
        if (view.phase === "Run")
          await page.getByRole("button", { name: "Finish Run", exact: true }).waitFor();
        if (view.phase === "Sync" && view.commands.startsWith("spacex uplink")) {
          await page.getByRole("button", { name: "Uplink", exact: true }).waitFor();
          await page.getByRole("button", { name: "End Sync", exact: true }).waitFor();
          assert.equal(await page.getByRole("button", { name: "Begin Uplink", exact: true }).count(), 0);
          assert.equal(await page.getByRole("button", { name: "Orbital operations", exact: true }).count(), 0);
        }
      }
      if (name === "spacex" && command === "spacex" && view.phase === "Init" &&
          ["reinforce", "reconnect"].includes(args[0])) {
        const reconnect = page.getByRole("button", { name: "Reconnect", exact: true });
        const popup = page.locator(".term-popover:popover-open p");
        const actionText = await reconnect.locator("small").innerText();
        assert.match(actionText, /any number of eligible StarShield stations to StarLink/);
        assert.match(actionText, /the faction that rules its clearing draws one card/);
        await page.getByRole("tab", { name: "Turn sheet", exact: true }).click();
        await page.locator(".turn-sheet").getByRole("button", { name: "Info: Reconnect", exact: true }).click();
        assert.equal(await popup.innerText(), actionText);
        await page.keyboard.press("Escape");
        await page.getByRole("tab", { name: "Board", exact: true }).click();
      }
      const watcher = page.waitForResponse((item) =>
        item.url().endsWith("/action"),
      );
      // The guided control checks below may fail before we await the response.
      void watcher.catch(() => {});
      await control.press("Enter");
      if (command === "att" && args[0] === "exchange") {
        const operation = page.locator(
          'button[data-next-option="exchange"]:enabled',
        );
        const help = page.getByRole("button", {
          name: "Info: Exchange",
          exact: true,
        });
        const before = await operation.boundingBox();
        await help.press("Enter");
        await page
          .locator(":popover-open")
          .getByText(/Establish an Exchange at a clearing/)
          .waitFor();
        assert.deepEqual(await operation.boundingBox(), before);
        if (process.env.SUDO_EXPANSION_SCREENSHOT)
          await page.screenshot({
            path: process.env.SUDO_EXPANSION_SCREENSHOT,
          });
        await help.press("Escape");
      }
      if (preselected) assert.equal(preselected, args[0]);
      for (const arg of preselected ? args.slice(1) : args) {
        let option = page.locator(
          `button[data-next-option="${arg}"]:enabled`,
        );
        if (command === "worm-damage") {
          await option.waitFor();
          await page.getByRole("tab", { name: "Turn sheet" }).click();
          option = page.locator(`button[data-module-slot="${arg}"]:enabled`);
        }
        await option.press("Enter").catch(async (cause) => {
          const rail = await page.locator(".action-scroll").innerText();
          const offered = await page.locator("[data-next-option]").evaluateAll(
            (items) => items.map((item) => item.dataset.nextOption),
          );
          throw new Error(`${action} at revision ${view.revision}, choosing ${arg} from ${offered.join(", ")}. ${rail}`, { cause });
        });
      }
      const confirm = page.locator("[data-submit-choice]:enabled");
      const needsConfirmation = await Promise.race([
        confirm.waitFor().then(() => true),
        watcher.then(() => false),
      ]);
      if (needsConfirmation) await confirm.press("Enter");
      const reply = await watcher;
      assert(
        reply.ok(),
        `${name} · ${seat} · ${action} · ${await reply.text()}`,
      );
      await page
        .locator(`.match-shell[data-revision="${view.revision + 1}"]`)
        .waitFor();
    }
    const expected: ReplayView[] = Array.from({ length: seats }, (_, i) =>
      call("view", i + 1),
    );
    for (const [i, view] of expected.entries()) {
      assert(
        nativeResult.includes(view.details),
        name + " mismatched native view for seat " + (i + 1),
      );
      assert(
        nativeResult.includes(view.log),
        name + " mismatched native log for seat " + (i + 1),
      );
      const page = pages[i];
      await page
        .locator(`.match-shell[data-revision="${view.revision}"]`)
        .waitFor();
      for (const tab of ["Players", "Turn sheet", "Modules", "Log", "Board"]) {
        await page.getByRole("tab", { name: tab, exact: true }).press("Enter");
        assert(
          await page.evaluate(
            () => document.documentElement.scrollWidth <= innerWidth + 1,
          ),
          name + " desktop overflow in " + tab,
        );
      }
      if (name === "aws" && i === 1) {
        await page.getByRole("tab", { name: "Players", exact: true }).click();
        await page.getByRole("tab", { name: "AWS", exact: true }).click();
        const services = page.locator(".managed-service");
        assert.equal(await services.count(), view.aws?.catalog.length);
        const tiers = page.locator(".managed-service-track");
        assert.deepEqual(await tiers.locator("h4").allTextContents(), [
          "Tier 1 · Reveal 2",
          "Tier 2 · Reveal 3",
          "Tier 3 · Reveal 4",
        ]);
        assert((await services.allInnerTexts()).every((text) => !/Tier|Reveal/.test(text)));
        await services.getByRole("img", { name: "Not enabled", exact: true }).first().waitFor();
        assert.equal(await page.getByText("remaining tier quotas", { exact: false }).count(), 1);
        const desktop = page.viewportSize();
        assert(desktop);
        const service = services.first();
        const trigger = service.getByRole("button", {
          name: "Info: CloudFormation",
        });
        for (const width of [desktop.width, 387]) {
          await page.setViewportSize({ ...desktop, width });
          await trigger.scrollIntoViewIfNeeded();
          const bounds = await service.boundingBox();
          await trigger.click();
          const popup = service.locator(":popover-open");
          await popup.waitFor();
          const popupBounds = await popup.boundingBox();
          assert(bounds && popupBounds);
          assert(
            popupBounds.y + popupBounds.height <= bounds.y + 1 ||
              popupBounds.y >= bounds.y + bounds.height - 1,
            "CloudFormation info should open clear of its service row",
          );
          assert.deepEqual(await service.boundingBox(), bounds);
          await trigger.press("Escape");
          await popup.waitFor({ state: "hidden" });
        }
        await page.setViewportSize(desktop);
      }
      if (name === "constellation" && i === 0) {
        await page.getByRole("tab", { name: "Hand", exact: true }).click();
        const orbital = page.locator(".card-tile.suit-orbital").first();
        await orbital.waitFor();
        const colors = await orbital.evaluate((card) => {
          const style = getComputedStyle(card);
          return ["--suit", "--faction-spacex"].map((name) => style.getPropertyValue(name).trim());
        });
        assert(colors[0]);
        assert.equal(colors[0], colors[1]);
      }
    }
    if (name === "botnet") {
      const [owner, observer] = expected;
      assert(owner.botnet?.ownSupply);
      assert.equal(observer.botnet?.ownSupply, undefined);
      assert(
        owner.nodes.some(({ tokens }) =>
          tokens?.some(
            ({ faction, name }) =>
              faction === "Botnet" && name !== "Face-down Payload",
          ),
        ),
      );
      assert(
        observer.nodes.some(({ tokens }) =>
          tokens?.some(({ name }) => name === "Face-down Payload"),
        ),
      );
    }
    if (name === "spacex") {
      const page = pages[0];
      await page.getByRole("tab", { name: "Turn sheet", exact: true }).click();
      await page.locator(".sheet-row > span:first-child").filter({ hasText: /^Take up to 3 actions$/ }).waitFor();
      for (const name of ["Reinforce", "Reconnect", "Deploy", "Escalate", "Retaliate", "Uplink", "Draw and discard"])
        await page.getByRole("button", { name: "Info: " + name, exact: true }).waitFor();
      assert.equal(await page.getByRole("heading", { name: "Ground stations and Constellation" }).count(), 0);
    }
    const nativeRecord = await readFile(record, "utf8");
    assert.deepEqual(call("restore", nativeRecord), {});
    assert.deepEqual(
      Array.from({ length: seats }, (_, i) => call("view", i + 1)),
      expected,
    );
    await checks(expected);
    assert.deepEqual(windows, [], name);
    console.log("Browser and native expansion replay passed for " + name + ".");
  } catch (error) {
    throw new Error("Expansion replay failed for " + name, { cause: error });
  } finally {
    await Promise.all(contexts.map((context) => context.close()));
  }
}

async function expansionReplays() {
  const selected = process.env.SUDO_EXPANSION_CASE;
  const interactionOnly = selected === "interactions";
  if (
    !selected ||
    (!interactionOnly &&
      !/^(defense|constellation|transit-|lease-)/.test(selected))
  ) {
    const { expansionFixtures } = await import("./choices.mts");
    const factions = new Set([
      "aws",
      "att",
      "botnet",
      "swarm",
      "scale",
      "spacex",
      "crowdstrike",
      "bears",
    ]);
    const inGroup = (name: string) =>
      selected === "factions"
        ? factions.has(name)
        : selected === "setup"
          ? /^(standard|draft)-/.test(name)
          : selected === "worms"
            ? !factions.has(name) && !/^(standard|draft)-/.test(name)
            : false;
    for (const fixture of expansionFixtures.filter(
      ({ name }) => !selected || name === selected || inGroup(name),
    ))
      await replayExpansion(fixture);
  }
  const readRecord = (name: string) =>
    readFile(new URL("./fixtures/" + name + ".sudo", import.meta.url), "utf8");
  if (!selected || interactionOnly || selected === "defense") {
    const initial = await readRecord("defense");
    assert.deepEqual(call("restore", initial), {});
    const defense = call("view", 3).defenseSupport;
    assert.equal(defense.hits, 1);
    assert.equal(defense.crowdstrike, 2);
    assert.equal(defense.orbital, 1);
    await replayExpansion(
      {
        name: "defense",
        seats: 4,
        initial,
        actions: [[3, "support-losses 0 1"]],
      },
      (views) => {
        const node = views[0].nodes.find(
          ({ id }) => id === views[2].response?.node || id === "B1",
        );
        assert(node);
        assert.equal(node.processes[0], 2);
        assert.equal(node.processes[1], 0);
      },
    );
  }
  if (!selected || interactionOnly || selected === "constellation") {
    const initial = await readRecord("constellation");
    assert.deepEqual(call("restore", initial), {});
    const card = call("view", 1).spacex.constellation.at(-1);
    assert.equal(card.suit, "Orbital");
    await replayExpansion(
      {
        name: "constellation",
        seats: 2,
        initial,
        actions: [
          [1, "constellation"],
          [1, "end"],
        ],
      },
      ([space, virus]) => {
        assert(space.hand.some(({ id }) => id === card.id));
        assert.equal(space.spacex?.constellation?.length, 0);
        assert(!virus.discard.some(({ id }) => id === card.id));
        const virusLog = virus.details
          .split("\n")
          .find((line) => line.startsWith("Virus Log"));
        assert(virusLog);
        assert(!virusLog.split(" ").includes(String(card.id)));
      },
    );
  }
  for (const [service, maps] of [
    ["transit", ["campus", "backbone"]],
    [
      "lease",
      ["campus", "backbone", "switchboard", "firewall", "partition", "outage"],
    ],
  ] as const)
    for (const map of maps) {
      const name = service + "-" + map;
      if (selected && !interactionOnly && selected !== name) continue;
      const initial = await readRecord(name);
      assert.deepEqual(call("restore", initial), {});
      const [move, battle] = ["move", "battle"];
      const fresh = call("view", 2);
      const probe: ChoiceProbe = (batch) =>
        engineCall(engine, "probe", 2, fresh.revision, batch.join("\n"));
      assert(legalChoices(fresh, "buy-att", [service], probe).complete);
      const actions: [number, string][] = [
        [2, "buy-att " + service],
        [2, "end"],
      ];
      for (const [seat, action] of actions)
        assert.deepEqual(
          call("action", seat, call("view", seat).revision, action),
          {},
        );
      const before: ReplayView = call("view", 2);
      assert(before.att?.[service]);
      if (service === "transit") {
        const target = before.links.find(
          (link) =>
            link.kind === "backbone" &&
            [link.from, link.to].some(
              (site) => before.nodes.find(({ id }) => id === site)?.ruler === 2,
            ),
        );
        assert(target);
        const forward =
          before.nodes.find(({ id }) => id === target.from)?.ruler === 2;
        actions.push([
          2,
          move +
            " " +
            (forward
              ? target.from + " " + target.to
              : target.to + " " + target.from) +
            " 1",
        ]);
      } else {
        const target = before.nodes.find(
          ({ processes }) =>
            processes[0] === 1 && processes[1] === 0 && processes[2] === 1,
        );
        assert(target);
        actions.push([2, battle + " " + target.id + " 3"], [3, "pass"]);
      }
      await replayExpansion(
        { name, seats: fresh.players.length, initial, actions },
        (views) => {
          if (service === "lease") assert.equal(views[1].att?.payments[1], 1);
        },
      );
    }
}

try {
  if (process.env.SUDO_EXPANSION_REPLAY) await expansionReplays();
  else if (process.env.SUDO_TRIAL) {
    const names =
      process.env.SUDO_TRIAL === "all"
        ? Object.keys(trials)
        : [process.env.SUDO_TRIAL];
    for (const name of names) {
      const [mode, roster, rounds, options] = trials[name];
      await guidedSamples(
        name,
        options?.seed ?? (name === "compile" ? 703 : 42),
        roster,
        {
          warmup: options?.warmup,
          mode,
          rounds,
        },
      );
    }
  } else {
    if (process.env.SUDO_FACTION_SAMPLES) {
      await guidedSamples("ROUNDS", 42, ["microsoft", "ibm"]);
      await guidedSamples("FOUR_SEAT_MONOPOLY", 56, [
        "microsoft",
        "gnu",
        "worm",
        "virus",
      ]);
    }
    await matchInformation();
    await handExtremes();
    await moduleOwnership();
    await serviceTrackLoss();
    await denseMaps();
    await boardMarch();
    await feedbackControls();
    await privateKeep();
    await reconnectBattle();
    console.log(
      "Desktop IBM queue, legal choices, private keep-three, and battle reconnect passed.",
    );
    if (!process.env.SUDO_GUIDED_ONLY) {
      await play("ROUNDS", 42, ["microsoft", "ibm"], "Points");
      await play(
        "THREE_SEAT_POINTS",
        53,
        ["microsoft", "gnu", "worm"],
        "Points",
      );
      await play(
        "FOUR_SEAT_MONOPOLY",
        56,
        ["microsoft", "gnu", "worm", "virus"],
        "Monopoly",
      );
      console.log("Seeded browser victories passed.");
    }
  }
} finally {
  await browser.close();
  await rm(temporary, { recursive: true, force: true });
}
