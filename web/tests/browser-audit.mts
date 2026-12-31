import assert from "node:assert/strict";
import { randomUUID } from "node:crypto";
import { readFile, rename, writeFile } from "node:fs/promises";
import { setTimeout as delay } from "node:timers/promises";
import type { Browser, BrowserContext, Locator, Page, Request, Response } from "playwright-core";
import type { MatchProjection } from "../client/protocol.ts";
import { chromium } from "playwright-core";
import { factionById, rosterError } from "../site/setup.mts";

type Bounds = Pick<DOMRectReadOnly, "left" | "right" | "top" | "bottom">;
type AuditFrame = { revision: string; interrupted: boolean; issues: string[] };

declare global {
  interface Window {
    auditInspect: () => void;
    auditDrain?: () => AuditFrame[];
  }
}

const base = process.argv[2] ?? "http://127.0.0.1:8787";
const expansion = process.env.SUDO_AUDIT_EXPANSION === "1";
const roster =
  process.env.SUDO_AUDIT_ROSTER?.split(",") ??
  (expansion
    ? ["aws", "att", "spacex", "crowdstrike"]
    : ["microsoft", "ibm", "gnu", "virus"]);
const wormPack = roster.includes("worm-two") ? "att" : "base";
assert.equal(
  rosterError({ players: 4, setup: "standard", factions: roster, wormPack }),
  "",
);
const lastFaction = factionById.get(roster.at(-1) ?? "");
assert(lastFaction);
const lastSeat = lastFaction[1];
const statePath = process.env.SUDO_AUDIT_STATE;
const restartAt = Number(process.env.SUDO_AUDIT_RESTART_AT);
let browser!: Browser;
let browserLost = false;
let stopping = false;
let storageStates: Awaited<ReturnType<BrowserContext["storageState"]>>[] | undefined;
let reviewedRevision = 0;
let pendingAction: { command: string; key: string; faction: string | null } | undefined;
let browserRecoveries = 0;
const sizes = [
  { width: 1280, height: 800 },
  { width: 1366, height: 768 },
  { width: 1440, height: 920 },
  { width: 1280, height: 800 },
];
const issues = new Map<string, { kind: string; seat: number; action: string; turn: number; revision: number | string | null }>();
let turn = 0;
let checks = 0;
let recoveryChecks = 0;
let acceptedActions = 0;
let tabChecks = 0;
let presses = 0;
let url!: string;
let checkpoint: { turn: number; seat: number; command: string; revision: number; step: number; rendered?: Record<string, unknown> } | undefined;
const pages: Page[] = [];
const apiRequests = new Map<string, number>();
const apiStarted = new WeakMap<Request, number>();
const latestViews = new WeakMap<Page, MatchProjection>();
const recentRequests: number[] = [];
const actionTimings: number[] = [];
const observerTimings: number[] = [];
let acceptedSockets = 0;
const factionActions = new Map<string, Set<string>>();
const auditStarted = performance.now();
let previousElapsed = 0;

for (const signal of ["SIGINT", "SIGTERM"])
  process.on(signal, () => {
    stopping = true;
    void browser?.close().catch(() => {});
  });

async function saveProgress() {
  if (!statePath) return;
  const temporary = statePath + "." + randomUUID();
  await writeFile(
    temporary,
    JSON.stringify({
      base,
      roster,
      url,
      storageStates,
      reviewedRevision,
      pendingAction,
      checks,
      recoveryChecks,
      browserRecoveries,
      acceptedActions,
      tabChecks,
      presses,
      apiRequests: [...apiRequests],
      actionTimings,
      observerTimings,
      acceptedSockets,
      recentRequests: recentRequests.filter(
        (time) => time > Date.now() - 60000,
      ),
      elapsed: previousElapsed + performance.now() - auditStarted,
      issues: [...issues],
      used: [...used],
      factionActions: [...factionActions].map(([faction, commands]) => [
        faction,
        [...commands],
      ]),
    }),
    { mode: 0o600, flag: "wx" },
  );
  await rename(temporary, statePath);
}

async function restoreProgress() {
  if (!statePath) return;
  const data = await readFile(statePath, "utf8").catch((error) => {
    if (error.code !== "ENOENT") throw error;
  });
  if (!data) return;
  const saved = JSON.parse(data);
  assert.equal(saved.base, base, "Checkpoint belongs to a different Worker");
  assert.deepEqual(saved.roster, roster, "Checkpoint uses a different roster");
  ({
    url,
    storageStates,
    reviewedRevision,
    pendingAction,
    checks,
    recoveryChecks,
    browserRecoveries,
    acceptedActions,
    tabChecks,
    presses,
  } = saved);
  for (const entry of saved.used) used.add(entry);
  for (const [kind, issue] of saved.issues) issues.set(kind, issue);
  for (const [operation, count] of saved.apiRequests ?? [])
    apiRequests.set(operation, count);
  actionTimings.push(...(saved.actionTimings ?? []));
  observerTimings.push(...(saved.observerTimings ?? []));
  acceptedSockets = saved.acceptedSockets ?? 0;
  recentRequests.push(...(saved.recentRequests ?? []));
  previousElapsed = saved.elapsed ?? 0;
  for (const [faction, commands] of saved.factionActions)
    factionActions.set(faction, new Set(commands));
}

async function finishReview(revision: number) {
  await reviewViews(revision, pendingAction?.command ?? "Match started");
  if (pendingAction && revision > reviewedRevision) {
    acceptedActions++;
    const { faction, command, key } = pendingAction;
    used.add(key);
    if (faction) {
      const actions = factionActions.get(faction) ?? new Set<string>();
      actions.add(command);
      factionActions.set(faction, actions);
    }
  }
  reviewedRevision = revision;
  pendingAction = undefined;
  await saveProgress();
}

function record(kind: string, seat: number, action: string, revision: number | string | null) {
  if (!issues.has(kind))
    issues.set(kind, { kind, seat, action, turn, revision });
}

async function check(action: string, selected = pages) {
  const observations = await Promise.all(
    selected.map((page) => page.evaluate(() => window.auditDrain?.() ?? [])),
  );
  for (const [index, page] of selected.entries()) {
    const seat = pages.indexOf(page) + 1;
    const frames = observations[index];
    for (const frame of frames) {
      checks++;
      for (const issue of frame.issues)
        record(issue, seat, action, frame.revision);
    }
    const interrupted = frames.find((frame) => frame.interrupted);
    if (interrupted) {
      recoveryChecks++;
      // Foreground the seat so it can verify its connection and snapshot.
      await page.bringToFront();
      await page
        .locator("#status")
        .getByText("Connection interrupted. Reconnecting…")
        .waitFor({ state: "hidden", timeout: 12000 });
      const revision = await page
        .locator(".match-shell")
        .getAttribute("data-revision");
      if (!revision || Number(revision) < Number(interrupted.revision))
        record("Recovered a stale game revision", seat, action, revision);
    }
  }
}

async function activate(page: Page, locator: Locator, description: string, keyboard = false) {
  // Read every rendered state and pause play at each interaction.
  await check("Before " + description);
  await page.bringToFront();
  if (keyboard) await locator.press("Enter");
  else await locator.click();
  presses++;
  await check(description);
}

async function state(page: Page) {
  const revision = Number(
    await page.locator(".match-shell").getAttribute("data-revision"),
  );
  const deadline = Date.now() + 12000;
  while ((latestViews.get(page)?.revision ?? -1) < revision) {
    assert(
      Date.now() < deadline,
      "No browser response for match revision " + revision,
    );
    await delay(25);
  }
  const view = latestViews.get(page);
  assert(view, "Missing seat view");
  return view;
}

async function pace() {
  while (recentRequests.length) {
    const now = Date.now();
    while (recentRequests[0] < now - 60000) recentRequests.shift();
    // Leave room under the shared guest limit for the next guided action,
    // its observers' refreshes, and any reconnects.
    if (recentRequests.length < 224) return;
    await delay(recentRequests[recentRequests.length - 223] + 60100 - now);
  }
}

async function synchronize(revision: number, description: string) {
  for (const page of pages) {
    const current = page.locator(`.match-shell[data-revision="${revision}"]`);
    if (
      !(await current.count()) &&
      (await page.evaluate(() => document.hidden))
    )
      await page.bringToFront();
    await current.waitFor({ state: "attached" });
  }
  const rendered = performance.now();
  await check(description);
  return rendered;
}

async function reviewViews(revision: number, command: string) {
  const results = await Promise.all(
    pages.map(async (page) => {
      const view = await state(page);
      return page.evaluate(
        ({ faction, hand, logLength, inTurn }) => {
          const panel = () => document.querySelector("#match-panel")!;
          const section = () =>
            panel()?.querySelector<HTMLElement>(".board-workspace")?.dataset.section;
          const click = (selector: string) => document.querySelector<HTMLElement>(selector)!.click();
          const players = [];
          let modules;
          let opened = 0;
          const invalid = [];
          for (const tab of [
            "Faction",
            "Hand",
            "Players",
            "Modules",
            "Log",
            "Help",
            "Board",
          ]) {
            click(`[data-tab="${tab}"]`);
            const content = panel()?.querySelector(
              tab === "Board" ? ".board-surface" : ".tab-scroll",
            );
            if (section() !== tab || !content?.textContent?.trim()) {
              invalid.push(tab);
              continue;
            }
            opened++;
            window.auditInspect();
            if (tab === "Faction" && faction !== "Unassigned") {
              const sheet = panel().querySelector(".turn-sheet");
              if (
                sheet?.parentElement?.querySelector("h2")?.textContent !==
                faction + " turn sheet"
              )
                invalid.push("own turn sheet");
              if (
                sheet?.querySelectorAll('[aria-current="step"]').length !==
                Number(inTurn)
              )
                invalid.push("turn sheet phase marker");
            } else if (tab === "Hand") {
              const cards = [
                ...panel().querySelectorAll<HTMLElement>(".tab-scroll [data-card]"),
              ].map((card) => Number(card.dataset.card));
              if (JSON.stringify(cards.sort()) !== JSON.stringify(hand.sort()))
                invalid.push("private hand contents");
            } else if (tab === "Players") {
              for (const seat of Array.from(
                panel().querySelectorAll<HTMLElement>("[data-rival]"),
                (button) => button.dataset.rival,
              )) {
                click(`[data-rival="${seat}"]`);
                window.auditInspect();
                players.push(
                  panel().querySelector(".player-summary")?.textContent,
                );
              }
            } else if (tab === "Modules") {
              modules = [...panel().querySelectorAll<HTMLElement>(".module-tile")].map(
                (tile) => [tile.dataset.module, tile.dataset.owner ?? null],
              );
            } else if (
              tab === "Log" &&
              content.querySelectorAll(".log-list li").length !== logLength
            ) {
              invalid.push("seat-scoped log");
            }
          }
          return { opened, invalid, players, modules };
        },
        {
          faction: view.players[view.seat - 1].faction,
          hand: view.hand.map((card) => card.id),
          logLength: view.log.trim().split("\n").filter(Boolean).length,
          inTurn: Boolean(
            view.phase && !view.winner && view.active === view.seat,
          ),
        },
      );
    }),
  );
  for (const [index, result] of results.entries()) {
    tabChecks += result.opened;
    for (const tab of result.invalid)
      record("Missing or empty " + tab + " view", index + 1, command, revision);
    for (const key of ["players", "modules"] as const)
      if (JSON.stringify(result[key]) !== JSON.stringify(results[0][key]))
        record(
          "Seats disagree about public " + key,
          index + 1,
          command,
          revision,
        );
  }
  await check(command + " in every match tab");
}

const priority = new Map([
  ["microsoft/Init", ["licenses"]],
  [
    "microsoft/Run",
    ["compile", "build", "battle", "march", "roll-out", "issue"],
  ],
  ["ibm/Init", ["submit", "cold-start"]],
  ["ibm/Run", ["compile", "job", "operator"]],
  ["gnu/Init", ["clean-install", "distribute"]],
  ["gnu/Run", ["compile", "train", "commit"]],
  ["gnu/Sync", ["battle", "recruit", "move", "organize"]],
  ["virus/Init", ["convert", "replace", "raid"]],
  ["virus/Run", ["virus-score", "replicate", "infect", "store"]],
  ["virus/Sync", ["compile"]],
  ["worm/Init", ["refresh", "hop"]],
  ["worm/Run", ["subroutine", "scan", "battle", "worm-move"]],
  [
    "aws/Run",
    ["aws-connect", "aws-build", "aws-recruit", "aws-service", "aws-enable"],
  ],
  ["at&t/Run", ["att"]],
  ["spacex/Run", ["spacex"]],
  ["crowdstrike/Init", ["crowd"]],
  ["crowdstrike/Run", ["crowd"]],
  ["crowdstrike/Sync", ["crowd"]],
  ["botnet/Init", ["botnet"]],
  ["botnet/Run", ["botnet"]],
  ["ai swarm/Run", ["swarm"]],
  ["ai swarm/Sync", ["swarm"]],
  ["scale ai/Init", ["scale"]],
  ["scale ai/Run", ["scale"]],
  ["scale ai/Sync", ["scale"]],
  ["dancing bears/Run", ["bears"]],
  ["dancing bears/Sync", ["bears"]],
]);
const used = new Set();
const TabNames = [
  "Hand",
  "Turn sheet",
  "Players",
  "Modules",
  "Log",
  "Help",
  "Board",
];

function pick(available: string[], view: MatchProjection) {
  if (view.response) return available.includes("pass") ? "pass" : available[0];
  const faction = view.players[view.seat - 1].faction.toLowerCase();
  const ranked =
    priority.get(faction.replace(/ 2$/, "") + "/" + view.phase) ?? [];
  return (
    ranked.find(
      (command) =>
        available.includes(command) &&
        (command === "job" || !used.has(`${turn}/${view.phase}/${command}`)),
    ) ?? (available.includes("end") ? "end" : available[0])
  );
}

async function play(page: Page, command: string, revision: number) {
  const submission: { response?: Response } = {};
  const attachResponse = (response: Response) => {
    if (response.url().endsWith("/action")) submission.response = response;
  };
  page.on("response", attachResponse);
  checkpoint = {
    turn,
    seat: pages.indexOf(page) + 1,
    command,
    revision,
    step: 0,
  };
  try {
    const controls = page.locator(`[data-open-action="${command}"]:enabled`);
    await activate(
      page,
      command === "spacex" ? controls.first() : controls,
      command,
      true,
    );
    for (let step = 0; !submission.response && step < 30; step++) {
      checkpoint.step = step;
      const outcome = await page.waitForFunction(
        (revision) => {
          if (
            document.querySelector<HTMLElement>(".match-shell")?.dataset.revision !==
            String(revision)
          )
            return "advanced";
          if (document.querySelector("button[data-submit-choice]:enabled"))
            return "confirm";
          if (document.querySelector("button[data-next-option]:enabled"))
            return "next";
          if (
            document
              .querySelector(".action-scroll")
              ?.textContent.includes("No legal choices in the current state.")
          )
            return "empty";
          return null;
        },
        revision,
        { polling: 50 },
      );
      const ready = await outcome.jsonValue();
      await outcome.dispose();
      if (submission.response || ready === "advanced") break;
      assert.notEqual(
        ready,
        "empty",
        "A legal action opened a draft without legal choices",
      );
      if (ready === "confirm") {
        await activate(
          page,
          page.locator("button[data-submit-choice]:enabled"),
          "Confirm " + command,
          true,
        );
        break;
      }
      const next = page.locator("button[data-next-option]:enabled").first();
      const abend = await next.evaluate((button) =>
        button.classList.contains("abend-option"),
      );
      await activate(page, next, "Choose " + command, true);
      if (abend) break;
    }
    await page
      .locator(`.match-shell[data-revision="${revision + 1}"]`)
      .waitFor({ state: "attached" });
    const pending = submission.response;
    assert(pending && pending.ok(), "Action was not accepted: " + command);
    const rendered = await synchronize(revision + 1, command + " accepted");
    const started = apiStarted.get(pending.request());
    if (started !== undefined) observerTimings.push(rendered - started);
  } catch (error) {
    if (browserLost) throw error;
    checkpoint.rendered = await page.evaluate(() => ({
      revision: document.querySelector<HTMLElement>(".match-shell")?.dataset.revision,
      draft: Boolean(document.querySelector(".decision-grid")),
      enabledChoices: document.querySelectorAll(
        "button[data-next-option]:enabled",
      ).length,
      queuedChoices: document.querySelectorAll(
        '[data-choice-state="selectable"]',
      ).length,
      loadingChoices: Boolean(
        Array.from(
          document.querySelectorAll(".decision-grid [role=status]"),
        ).some((status) => status.textContent === "Finding legal choices…"),
      ),
      confirm: Boolean(
        document.querySelector("button[data-submit-choice]:enabled"),
      ),
      connectionBlocked: Boolean(document.querySelector("#app[inert]")),
    }));
    throw error;
  } finally {
    page.off("response", attachResponse);
  }
}

async function openPlayers() {
  browserLost = false;
  browser = await chromium.launch({
    executablePath: process.env.CHROMIUM_PATH,
    args: ["--no-sandbox"],
    handleSIGINT: false,
    handleSIGTERM: false,
  });
  browser.on("disconnected", () => {
    browserLost = true;
  });
  pages.length = 0;
  const contexts = await Promise.all(
    sizes.map((viewport, index) =>
      browser.newContext({ viewport, storageState: storageStates?.[index] }),
    ),
  );
  for (const context of contexts) {
    await context.addInitScript(() => {
      const frames: AuditFrame[] = [];
      function inspect() {
        const issues = [];
        const shell = document.querySelector<HTMLElement>(".match-shell");
        const board = document.querySelector(".network-map");
        const rail = document.querySelector(".map-dock");
        const footer = document.querySelector(".action-footer");
        const status = document.querySelector("#status")?.textContent;
        const inBounds = (box: Bounds, area: Bounds, padding = 0) =>
          box.left >= area.left + padding - 1 &&
          box.right <= area.right - padding + 1 &&
          box.top >= area.top + padding - 1 &&
          box.bottom <= area.bottom - padding + 1;
        if (document.documentElement.scrollWidth > innerWidth + 1)
          issues.push("Horizontal page overflow");
        if (board) {
          const area = board.getBoundingClientRect();
          const clearings = Array.from(board.querySelectorAll(".clearing")).map(
            (node) => node.getBoundingClientRect(),
          );
          if (clearings.some((box) => !inBounds(box, area, 5)))
            issues.push("Clearing or target ring clipped");
          if (
            clearings.some((box, index) =>
              clearings
                .slice(index + 1)
                .some(
                  (other) =>
                    box.left < other.right &&
                    box.right > other.left &&
                    box.top < other.bottom &&
                    box.bottom > other.top,
                ),
            )
          )
            issues.push("Clearing controls overlap");
        }
        if (rail && rail.getBoundingClientRect().bottom > innerHeight + 1)
          issues.push("Action rail extends below viewport");
        if (shell) {
          const progress = shell.querySelector(".turn-strip");
          if (
            progress?.textContent.includes("Setup") &&
            progress.textContent.trim() !== "Setup"
          )
            issues.push("Setup names the seeded first player during placement");
          const actionRows = [
            ...shell.querySelectorAll<HTMLElement>(".action-list > button"),
          ];
          for (const [index, row] of actionRows.entries()) {
            const previous = actionRows[index - 1];
            if (
              !previous ||
              row.dataset.choiceState !== "unavailable" ||
              previous.dataset.choiceState !== "unavailable"
            )
              continue;
            const outsets = [previous, row].map(
              (button) =>
                -parseFloat(
                  getComputedStyle(button, "::after").insetBlockStart,
                ),
            );
            const gap =
              row.getBoundingClientRect().top -
              previous.getBoundingClientRect().bottom;
            if (gap <= outsets[0] + outsets[1])
              issues.push("Adjacent dashed action rings touch");
          }
          if (progress) {
            const turn = progress.getBoundingClientRect();
            const banners = document.querySelectorAll(
              ".turn-marker, .score-marker",
            );
            if (banners.length > 1)
              issues.push("Turn feedback banners overlap");
            for (const marker of banners) {
              const cue = marker.getBoundingClientRect();
              if (
                cue.right > turn.left &&
                cue.left < turn.right &&
                cue.bottom > turn.top &&
                cue.top < turn.bottom
              ) {
                issues.push("A result cue obscures the turn counter");
              }
            }
          }
          const states = shell.querySelectorAll<HTMLElement>("[data-choice-state]");
          const reduced = shell.classList.contains("reduce-map-motion");
          for (const control of states) {
            const state = control.dataset.choiceState;
            const ring = getComputedStyle(control, "::after");
            if (
              state === "selectable" &&
              ring.animationName !== (reduced ? "none" : "action-ripple")
            )
              issues.push("Selectable controls use inconsistent motion");
            if (state === "selected" && ring.borderTopStyle !== "double")
              issues.push("A selected item is missing its double border");
            if (
              state === "selected" &&
              control.hasAttribute("data-next-option") &&
              (!control.hasAttribute("data-choice-available") ||
                getComputedStyle(control, "::before").animationName !==
                  (reduced ? "none" : "action-ripple"))
            )
              issues.push("A selected item that is still legal has no ripple");
            if (
              state === "unavailable" &&
              (ring.borderTopStyle !== "dashed" ||
                parseFloat(ring.borderTopWidth) < 3)
            )
              issues.push("An unavailable choice is missing its dashed border");
            if (
              state === "unavailable" &&
              control.classList.contains("clearing") &&
              parseFloat(ring.insetInlineStart) >=
                -parseFloat(ring.borderInlineStartWidth)
            )
              issues.push("The dashed ring touches the clearing suit border");
          }
          const rings = shell
            .getAnimations({ subtree: true })
            .filter((animation) => animation instanceof CSSAnimation && animation.animationName === "action-ripple");
          if (rings.some((ring) => ring.startTime !== rings[0].startTime))
            issues.push("Action rings are out of sync");
        }
        if (
          footer &&
          rail &&
          !inBounds(
            footer.getBoundingClientRect(),
            rail.getBoundingClientRect(),
          )
        )
          issues.push("Confirmation row clipped");
        for (const popup of document.querySelectorAll(
          ".term-popover:popover-open",
        )) {
          if (
            !inBounds(popup.getBoundingClientRect(), {
              left: 0,
              top: 0,
              right: innerWidth,
              bottom: innerHeight,
            })
          )
            issues.push("Info popup clipped");
        }
        for (const node of document.querySelectorAll(
          ".action-scroll button, .match-tabs button",
        )) {
          if (!node.textContent.trim() && !node.getAttribute("aria-label"))
            issues.push("Unlabeled control");
          if (
            /\b(?:Aws|Att|Spacex|Crowdstrike|Scale ai)\b/.test(node.textContent)
          )
            issues.push("Expansion faction name has incorrect spelling");
          if (
            [...node.textContent.matchAll(/\b(?:IBM|GNU)\b/gi)].some(
              ([name]) => name !== name.toUpperCase(),
            )
          )
            issues.push("Faction acronym has incorrect capitalization");
        }
        // Store structural observations only. Names, card text, and room IDs
        // never enter evidence, including for nonacting players.
        frames.push({
          revision: shell?.dataset.revision ?? "lobby",
          interrupted: Boolean(
            shell && status?.includes("Connection interrupted"),
          ),
          issues,
        });
      }
      window.auditInspect = inspect;
      window.auditDrain = () => {
        inspect();
        return frames.splice(0);
      };
      window.addEventListener("DOMContentLoaded", () => {
        const observe = new MutationObserver(inspect);
        for (const id of ["app", "status"]) {
          const target = document.getElementById(id);
          if (target)
            observe.observe(target, {
              childList: true,
              attributes: true,
              subtree: true,
            });
        }
      });
    });
    const page = await context.newPage();
    page.on("crash", () => {
      browserLost = true;
    });
    page.on("close", () => {
      browserLost = true;
    });
    page.setDefaultTimeout(12000);
    page.on("pageerror", () =>
      record("Uncaught browser error", pages.indexOf(page) + 1, "Render", null),
    );
    page.on("websocket", (socket) => {
      if (!new URL(socket.url()).pathname.endsWith("/events")) return;
      socket.on("framereceived", ({ payload }) => {
        if (typeof payload === "string" && payload.includes('"type":"ready"'))
          acceptedSockets++;
      });
    });
    page.on("request", (request) => {
      const path = new URL(request.url()).pathname;
      if (!path.startsWith("/api/v1/rooms")) return;
      const operation = path.split("/").at(-1) ?? "";
      apiRequests.set(operation, (apiRequests.get(operation) ?? 0) + 1);
      recentRequests.push(Date.now());
      if (operation === "action") apiStarted.set(request, performance.now());
    });
    page.on("response", (response) => {
      const started = apiStarted.get(response.request());
      if (started !== undefined && response.ok())
        actionTimings.push(performance.now() - started);
      if (response.ok() && new URL(response.url()).pathname.endsWith("/view"))
        void response
          .json()
          .then((view: MatchProjection) => {
            if (view.revision >= (latestViews.get(page)?.revision ?? -1))
              latestViews.set(page, view);
          })
          .catch(() => {}); // A closing browser may cancel a response body.
      if (
        response.status() === 429 &&
        new URL(response.url()).pathname.startsWith("/api/v1/rooms")
      )
        record(
          "The guest rate limiter interrupted a four-seat game",
          pages.indexOf(page) + 1,
          "Hosted request",
          null,
        );
    });
    pages.push(page);
  }
}

async function openMatch() {
  const [host, ...guests] = pages;
  if (storageStates) {
    await Promise.all(
      pages.map(async (page) => {
        await page.goto(url);
        await page.locator(".match-shell").waitFor();
      }),
    );
    const view = await state(host);
    turn = view.turn ?? 0;
    assert(
      view.revision === reviewedRevision ||
        (pendingAction && view.revision === reviewedRevision + 1),
      "Unexpected room revision while recovering the audit",
    );
    await synchronize(view.revision, "Reconnected match");
    if (view.revision > reviewedRevision) await finishReview(view.revision);
    else await reviewViews(view.revision, "Reconnected match");
    console.log("Resumed four seats at revision", view.revision);
    return;
  }
  await host.goto(base);
  await activate(
    host,
    host.getByRole("button", { name: "Create room" }),
    "Create room",
  );
  await host.waitForURL("**/rooms/*");
  url = host.url();
  await host.locator("select[name=players]").selectOption("4");
  if (wormPack !== "base")
    await host.locator("select[name=wormPack]").selectOption(wormPack);
  for (const [index, faction] of roster.entries())
    await host.locator("select[name=faction]").nth(index).selectOption(faction);

  await activate(
    host,
    host.getByRole("button", { name: "Save settings" }),
    "Save room settings",
  );
  await host.getByText("Seat 4 · " + lastSeat + " · Open").waitFor();
  for (const [index, guest] of guests.entries()) {
    await guest.goto(url);
    await activate(
      guest,
      guest.getByRole("button", { name: `Claim seat ${index + 2}` }),
      "Claim seat",
    );
    await guest
      .locator("#identity")
      .getByText(`Seat ${index + 2}`)
      .waitFor();
  }
  for (const page of pages)
    await activate(
      page,
      page.getByRole("button", { name: "Ready", exact: true }),
      "Ready",
    );
  await activate(
    host,
    host.getByRole("button", { name: "Start match" }),
    "Start match",
  );
  await synchronize(0, "Match started");
  storageStates = await Promise.all(
    pages.map((page) => page.context().storageState()),
  );
  await finishReview(0);
}

async function auditMatch() {
  const [host] = pages;
  let winner = 0;
  let announcedTurn = 0;
  for (let count = 0; count < 500; count++) {
    await pace();
    const view = await state(host);
    turn = view.turn ?? 0;
    winner = view.winner ?? 0;
    if (winner || turn > 20) break;
    const active = view.response?.responder ?? view.active;
    let page;
    let available: string[] = [];
    for (const candidate of [
      pages[active - 1],
      ...pages.filter((p) => p !== pages[active - 1]),
    ]) {
      const controls = candidate.locator("[data-open-action]:enabled");
      available = await controls.evaluateAll((nodes) =>
        nodes.flatMap((node) => node instanceof HTMLElement && node.dataset.openAction ? [node.dataset.openAction] : []),
      );
      if (available.length) {
        page = candidate;
        break;
      }
    }
    if (!page) {
      await host.waitForTimeout(120);
      continue;
    }
    const actor = await state(page);
    if (
      actor.phase === "Init" &&
      actor.turn <= 4 &&
      !used.has(`tabs/${actor.turn}`)
    ) {
      used.add(`tabs/${actor.turn}`);
      for (const name of TabNames) {
        await activate(
          page,
          page.getByRole("tab", { name, exact: true }),
          "Inspect " + name,
        );
        if (process.env.SUDO_AUDIT_SCREENSHOTS)
          await page.screenshot({
            path: `${process.env.SUDO_AUDIT_SCREENSHOTS}/turn-${turn}-${name.replace(" ", "-")}.png`,
          });
      }
      const info = page
        .getByRole("button", { name: /^Info: Clearing / })
        .first();
      await activate(page, info, "Open clearing information");
      await page.locator(".term-popover:popover-open").waitFor();
      await activate(page, info, "Close clearing information");
    }
    const command = pick(available, actor);
    pendingAction = {
      command,
      key: `${turn}/${actor.phase}/${command}`,
      faction:
        actor.turn && !actor.response
          ? actor.players[actor.seat - 1].faction
          : null,
    };
    await saveProgress();
    await play(page, command, actor.revision);
    if (actor.revision + 1 === restartAt && browserRecoveries === 0)
      await browser.close();
    await finishReview(actor.revision + 1);
    if (actor.turn && actor.turn !== announcedTurn) {
      announcedTurn = actor.turn;
      console.log("Turn", announcedTurn);
    }
  }
  assert(winner || turn === 21, "Stopped before a win or the end of turn 20");
  return winner;
}

try {
  await restoreProgress();
  let winner;
  let attempts = 0;
  let lastRecoveryRevision = -1;
  while (true) {
    try {
      await openPlayers();
      await openMatch();
      winner = await auditMatch();
      break;
    } catch (error) {
      if (stopping) throw error;
      if (!browserLost && !(error instanceof Error && error.name === "TimeoutError")) throw error;
      if (reviewedRevision !== lastRecoveryRevision) attempts = 0;
      if (attempts >= 3) throw error;
      lastRecoveryRevision = reviewedRevision;
      attempts++;
      browserRecoveries++;
      console.log(
        "Reopening four browser seats at reviewed revision",
        reviewedRevision,
      );
      await browser?.close();
      await saveProgress();
    }
  }
  for (const id of roster)
    assert(
      factionActions.has(factionById.get(id)?.[1] ?? ""),
      "No turn played as " + id,
    );
  console.log(
    JSON.stringify(
      {
        roster,
        exercised: [...factionActions.keys()],
        factionActions: Object.fromEntries(
          [...factionActions].map(([faction, commands]) => [
            faction,
            [...commands],
          ]),
        ),
        stop: winner ? { winner, turn } : { turn: 20 },
        checks,
        recoveryChecks,
        browserRecoveries,
        presses,
        acceptedActions,
        tabChecks,
        browserApiRequests: Object.fromEntries(apiRequests),
        acceptedSockets,
        elapsedSeconds: Number(
          ((previousElapsed + performance.now() - auditStarted) / 1000).toFixed(
            1,
          ),
        ),
        actionP95Ms: actionTimings.length
          ? Number(
              actionTimings
                .sort((a, b) => a - b)
                [Math.ceil(actionTimings.length * 0.95) - 1].toFixed(1),
            )
          : null,
        actionToAllSeatsRenderedP95Ms: observerTimings.length
          ? Number(
              observerTimings
                .sort((a, b) => a - b)
                [Math.ceil(observerTimings.length * 0.95) - 1].toFixed(1),
            )
          : null,
        issues: [...issues.values()],
      },
      null,
      2,
    ),
  );
  if (issues.size) process.exitCode = 1;
} catch (error) {
  if (stopping) {
    console.log("Audit stopped after reviewing revision", reviewedRevision);
    process.exitCode = 130;
  } else {
    console.error(
      JSON.stringify(
        {
          turn,
          checks,
          recoveryChecks,
          browserRecoveries,
          presses,
          acceptedActions,
          tabChecks,
          issues: [...issues.values()],
          checkpoint,
          error: error instanceof Error ? error.message : String(error),
        },
        null,
        2,
      ),
    );
    process.exitCode = 1;
  }
} finally {
  await browser?.close();
}
