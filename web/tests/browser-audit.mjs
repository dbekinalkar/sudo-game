import assert from "node:assert/strict";
import { chromium } from "playwright-core";

const base = process.argv[2] ?? "http://127.0.0.1:8787";
const expansion = process.env.SUDO_AUDIT_EXPANSION === "1";
const roster = expansion ? ["aws", "att", "spacex", "crowdstrike"] : null;
const lastSeat = expansion ? "CrowdStrike" : "Virus";
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox"],
});
const sizes = [
  { width: 1280, height: 800 },
  { width: 1366, height: 768 },
  { width: 1440, height: 920 },
  { width: 1280, height: 800 },
];
const issues = new Map();
let turn = 0;
let checks = 0;
let recoveryChecks = 0;
let presses = 0;
let url;
let checkpoint;
const pages = [];
const apiRequests = new Map();
const apiStarted = new WeakMap();
const actionTimings = [];
const auditStarted = performance.now();

function record(kind, seat, action, revision) {
  if (!issues.has(kind))
    issues.set(kind, { kind, seat, action, turn, revision });
}

async function check(action, selected = pages) {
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
      try {
        await page
          .locator("#app[inert]")
          .waitFor({ state: "detached", timeout: 6000 });
        const revision = await page
          .locator(".match-shell")
          .getAttribute("data-revision");
        if (!revision || Number(revision) < Number(interrupted.revision))
          record("Recovered a stale game revision", seat, action, revision);
      } catch {
        record(
          "Connection did not recover",
          seat,
          action,
          interrupted.revision,
        );
      }
    }
  }
}

async function activate(page, locator, description, keyboard = false) {
  // Read every rendered state and pause play at each interaction.
  await check("Before " + description);
  await page.bringToFront();
  if (keyboard) await locator.press("Enter");
  else await locator.click();
  presses++;
  await check(description);
}

async function state(page) {
  const path = new URL(url).pathname;
  const response = await page.request.get(base + "/api/v1" + path + "/view");
  assert(response.ok(), "Could not read authenticated match view");
  return await response.json();
}

async function synchronize(revision, description) {
  for (const page of pages) {
    const current = page.locator(`.match-shell[data-revision="${revision}"]`);
    if (
      !(await current.count()) &&
      (await page.evaluate(() => document.hidden))
    )
      await page.bringToFront();
    await current.waitFor();
  }
  await check(description);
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

function pick(available, view) {
  if (view.response) return available.includes("pass") ? "pass" : available[0];
  const faction = view.players[view.seat - 1].faction.toLowerCase();
  const ranked = priority.get(faction + "/" + view.phase) ?? [];
  return (
    ranked.find(
      (command) =>
        available.includes(command) &&
        (command === "job" || !used.has(`${turn}/${view.phase}/${command}`)),
    ) ?? (available.includes("end") ? "end" : available[0])
  );
}

async function play(page, command, revision) {
  let pending;
  const attachResponse = (response) => {
    if (response.url().endsWith("/action")) pending = response;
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
    await activate(
      page,
      page.locator(`[data-open-action="${command}"]:enabled`),
      command,
      true,
    );
    for (let step = 0; !pending && step < 30; step++) {
      checkpoint.step = step;
      const outcome = await page.waitForFunction(
        (revision) => {
          if (
            document.querySelector(".match-shell")?.dataset.revision !==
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
      if (pending || ready === "advanced") break;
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
      .waitFor();
    assert(pending?.ok(), "Action was not accepted: " + command);
    await synchronize(revision + 1, command + " accepted");
  } catch (error) {
    checkpoint.rendered = await page.evaluate(() => ({
      revision: document.querySelector(".match-shell")?.dataset.revision,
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

try {
  const contexts = await Promise.all(
    sizes.map((viewport) => browser.newContext({ viewport })),
  );
  for (const context of contexts) {
    await context.addInitScript(() => {
      const frames = [];
      function inspect() {
        const issues = [];
        const shell = document.querySelector(".match-shell");
        const board = document.querySelector(".network-map");
        const rail = document.querySelector(".map-dock");
        const footer = document.querySelector(".action-footer");
        const status = document.querySelector("#status")?.textContent;
        const inBounds = (box, area, padding = 0) =>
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
            ...shell.querySelectorAll(".action-list > button"),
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
          const states = shell.querySelectorAll("[data-choice-state]");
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
            .filter((animation) => animation.animationName === "action-ripple");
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
    page.setDefaultTimeout(12000);
    page.on("pageerror", () =>
      record("Uncaught browser error", pages.indexOf(page) + 1, "Render", null),
    );
    page.on("request", (request) => {
      const path = new URL(request.url()).pathname;
      if (!path.startsWith("/api/v1/rooms")) return;
      const operation = path.split("/").at(-1);
      apiRequests.set(operation, (apiRequests.get(operation) ?? 0) + 1);
      if (operation === "action") apiStarted.set(request, performance.now());
    });
    page.on("response", (response) => {
      const started = apiStarted.get(response.request());
      if (started !== undefined && response.ok())
        actionTimings.push(performance.now() - started);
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
  const [host, ...guests] = pages;
  await host.goto(base);
  await activate(
    host,
    host.getByRole("button", { name: "Create guest room" }),
    "Create guest room",
  );
  await host.waitForURL("**/rooms/*");
  url = host.url();
  await host.locator("select[name=players]").selectOption("4");
  if (roster)
    for (const [index, faction] of roster.entries())
      await host
        .locator("select[name=faction]")
        .nth(index)
        .selectOption(faction);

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

  let winner = 0;
  let announcedTurn = 0;
  for (let count = 0; count < 500; count++) {
    const view = await state(host);
    turn = view.turn ?? 0;
    winner = view.winner ?? 0;
    if (winner || turn > 20) break;
    const active = view.response?.responder ?? view.active;
    let page;
    let available;
    for (const candidate of [
      pages[active - 1],
      ...pages.filter((p) => p !== pages[active - 1]),
    ]) {
      const controls = candidate.locator("[data-open-action]:enabled");
      available = await controls.evaluateAll((nodes) =>
        nodes.map((node) => node.dataset.openAction),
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
      for (const name of TabNames)
        await activate(
          page,
          page.getByRole("tab", { name, exact: true }),
          "Inspect " + name,
        );
      if (process.env.SUDO_AUDIT_SCREENSHOTS)
        await page.screenshot({
          path: process.env.SUDO_AUDIT_SCREENSHOTS + "/turn-" + turn + ".png",
        });
      const info = page
        .getByRole("button", { name: /^Info: Clearing / })
        .first();
      await activate(page, info, "Open clearing information");
      await page.locator(".term-popover:popover-open").waitFor();
      await activate(page, info, "Close clearing information");
    }
    const command = pick(available, actor);
    used.add(`${turn}/${actor.phase}/${command}`);
    await play(page, command, actor.revision);
    if (actor.turn && actor.turn !== announcedTurn) {
      announcedTurn = actor.turn;
      console.log("Turn", announcedTurn);
    }
  }
  assert(winner || turn === 21, "Stopped before a win or the end of turn 20");
  console.log(
    JSON.stringify(
      {
        roster: roster ?? ["microsoft", "ibm", "gnu", "virus"],
        stop: winner ? { winner, turn } : { turn: 20 },
        checks,
        recoveryChecks,
        presses,
        browserApiRequests: Object.fromEntries(apiRequests),
        elapsedSeconds: Number(
          ((performance.now() - auditStarted) / 1000).toFixed(1),
        ),
        actionP95Ms: actionTimings.length
          ? Number(
              actionTimings
                .sort((a, b) => a - b)
                [Math.ceil(actionTimings.length * 0.95) - 1].toFixed(1),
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
  console.error(
    JSON.stringify(
      {
        turn,
        checks,
        recoveryChecks,
        presses,
        issues: [...issues.values()],
        checkpoint,
        error: error.message,
      },
      null,
      2,
    ),
  );
  process.exitCode = 1;
} finally {
  await browser.close();
}
