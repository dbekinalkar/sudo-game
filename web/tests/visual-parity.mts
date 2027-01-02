import assert from "node:assert/strict";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { join, resolve, extname, relative, isAbsolute } from "node:path";
import { fileURLToPath } from "node:url";
import type { BrowserContext, Locator, Page, ViewportSize } from "playwright-core";
import type { EngineOperation } from "../engine/bridge.mts";
import type { ChoiceView, ChoiceProbe } from "../engine/choice-view.mts";
import { chromium } from "playwright-core";
import createEngine from "../dist/engine/sudo_core.mjs";
import { engineCall } from "../engine/bridge.mts";
import { actionMenu, legalChoices } from "../engine/choices.mts";
import { reachCheckpoint } from "./faction-scenarios.mts";

const [mode, referenceArg, candidateArg, outputArg] = process.argv.slice(2);
assert(
  ["capture", "compare"].includes(mode) && referenceArg,
  "Usage: node web/tests/visual-parity.mts capture|compare REFERENCE_DIR [SITE_DIR] [DIFF_DIR]",
);
const reference = resolve(referenceArg);
const dist = resolve(
  candidateArg ?? fileURLToPath(new URL("../dist", import.meta.url)),
);
const output = resolve(outputArg ?? "web/build/visual-diffs");
const origin = "http://sudo-visual.test";
const room = "/rooms/0123456789abcdef0123456789abcdef";
const lobbyRoom = "/rooms/123456789abcdef0123456789abcdef0";
const types: Record<string, string> = {
  ".html": "text/html",
  ".css": "text/css",
  ".js": "text/javascript",
  ".mjs": "text/javascript",
  ".svg": "image/svg+xml",
  ".webp": "image/webp",
  ".wasm": "application/wasm",
};
const engine = await createEngine({
  wasmBinary: await readFile(
    new URL("../dist/engine/sudo_core.wasm", import.meta.url),
  ),
});
const call = (name: EngineOperation, ...values: (string | number)[]) =>
  JSON.parse(engineCall(engine, name, ...values));
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: [
    "--no-sandbox",
    "--disable-gpu",
    // The reference and candidate can enter separate compositor layers.
    // Compare glyph coverage without the display-specific RGB fringes.
    "--disable-lcd-text",
    "--num-raster-threads=1",
  ],
});
const failures: string[] = [];
let count = 0;
let roundingPixels = 0;

async function snapshot(page: Page, repaint = false, target?: Locator) {
  await page.evaluate(async (repaint) => {
    // Repaint inline images in the same frame in either renderer. Chromium can
    // resample an SVG differently when one client reuses its composited layer.
    for (const image of document.images) image.replaceWith(image.cloneNode());
    if (repaint) {
      const root = document.documentElement;
      const opacity = root.style.opacity;
      root.style.opacity = "0.99";
      await new Promise<void>((ready) =>
        requestAnimationFrame(() => requestAnimationFrame(() => ready())),
      );
      root.style.opacity = opacity;
    }
    await document.fonts.ready;
    await Promise.all(
      Array.from(document.images, (image) => image.decode().catch(() => {})),
    );
    await new Promise<void>((ready) =>
      requestAnimationFrame(() => requestAnimationFrame(() => ready())),
    );
  }, repaint);
  return (target ?? page).screenshot({
    animations: "disabled",
    caret: "hide",
    scale: "css",
  });
}

type PixelChanges = {
  count: number;
  maxDelta: number;
  blendPixels: number;
  edgePixels: number;
  strongPixels: number;
  roundingEdges: number;
  png: number[];
};
type PixelDifference = { count: 0 | null } | PixelChanges;

async function pixelDifference(page: Page, expected: Buffer, actual: Buffer): Promise<PixelDifference> {
  if (actual.equals(expected)) return { count: 0 };
  return page.evaluate(
    async ([left, right]) => {
      async function pixels(base64: string) {
        const bitmap = await createImageBitmap(
          await (await fetch("data:image/png;base64," + base64)).blob(),
        );
        const canvas = new OffscreenCanvas(bitmap.width, bitmap.height);
        const context = canvas.getContext("2d", { willReadFrequently: true });
        if (!context) throw new Error("Could not decode screenshot pixels.");
        context.drawImage(bitmap, 0, 0);
        return {
          canvas,
          context,
          image: context.getImageData(0, 0, bitmap.width, bitmap.height),
        };
      }
      const before = await pixels(left);
      const after = await pixels(right);
      if (
        before.image.width !== after.image.width ||
        before.image.height !== after.image.height
      )
        return { count: null };
      let count = 0;
      let maxDelta = 0;
      let blendPixels = 0;
      let edgePixels = 0;
      let strongPixels = 0;
      let roundingEdges = 0;
      function nearEdge(index: number, contrast: number) {
        const pitch = before.image.width * 4;
        const row = index % pitch;
        const columns = [
          0,
          ...(row >= 4 ? [-4] : []),
          ...(row + 4 < pitch ? [4] : []),
        ];
        const rows = [
          0,
          ...(index >= pitch ? [-pitch] : []),
          ...(index + pitch < before.image.data.length ? [pitch] : []),
        ];
        const neighbors = rows.flatMap((y) =>
          columns.map((x) => index + y + x),
        );
        return [0, 1, 2].some((channel) => {
          const levels = neighbors.map(
            (offset) => before.image.data[offset + channel],
          );
          return Math.max(...levels) - Math.min(...levels) >= contrast;
        });
      }
      for (let index = 0; index < after.image.data.length; index += 4) {
        const delta = Math.max(
          ...[0, 1, 2, 3].map((channel) =>
            Math.abs(
              before.image.data[index + channel] -
                after.image.data[index + channel],
            ),
          ),
        );
        if (delta) {
          count++;
          maxDelta = Math.max(maxDelta, delta);
          if (delta > 1) blendPixels++;
          if (delta > 4) {
            strongPixels++;
            if (nearEdge(index, 24)) edgePixels++;
          } else if (delta <= 2 && nearEdge(index, 8)) roundingEdges++;
          after.image.data.set([255, 0, 120, 255], index);
        } else {
          after.image.data[index + 3] = 70;
        }
      }
      if (!count) return { count: 0 as const };
      after.context.putImageData(after.image, 0, 0);
      const blob = await after.canvas.convertToBlob();
      const png = new Uint8Array(await blob.arrayBuffer());
      return {
        count,
        maxDelta,
        blendPixels,
        edgePixels,
        strongPixels,
        roundingEdges,
        png: Array.from(png),
      };
    },
    [expected.toString("base64"), actual.toString("base64")],
  );
}

function isAntialiasing(difference: PixelDifference): boolean {
  // Chromium may rasterize the same fractional edge differently after
  // compositing. Limit the exception to sparse, high-contrast edges.
  return (
    !process.env.SUDO_VISUAL_STRICT &&
    "maxDelta" in difference &&
    ((difference.maxDelta <= 2 &&
      ((difference.count <= 256 && difference.blendPixels <= 16) ||
        (difference.count <= 512 &&
          difference.roundingEdges === difference.count &&
          difference.blendPixels <= 32))) ||
      (difference.count <= 64 &&
        difference.maxDelta <= 64 &&
        difference.edgePixels === difference.strongPixels &&
        difference.blendPixels <= 24))
  );
}

async function screen(page: Page, name: string, target?: Locator) {
  let actual = await snapshot(page, false, target);
  const file = name + ".png";
  count++;
  if (mode === "capture") {
    // A baseline is immutable. Use a new directory for an intentional revision.
    await writeFile(join(reference, file), actual, { flag: "wx" });
    return;
  }
  const expected = await readFile(join(reference, file));

  let difference = await pixelDifference(page, expected, actual);
  // Repaint the retained layers when a few pixels differ. The retry uses the
  // same fixture and viewport, and large diffs always fail immediately.
  for (
    let index = 0;
    index < 2 &&
    difference.count !== null && difference.count > 0 &&
    difference.count <= 256 &&
    !isAntialiasing(difference);
    index++
  ) {
    actual = await snapshot(page, true, target);
    difference = await pixelDifference(page, expected, actual);
  }
  if (difference.count === 0) return;
  if (difference.count !== null && isAntialiasing(difference)) {
    roundingPixels += difference.count;
    return;
  }
  await mkdir(output, { recursive: true });
  await writeFile(join(output, name + "-expected.png"), expected);
  await writeFile(join(output, name + "-actual.png"), actual);
  if ("png" in difference && difference.png)
    await writeFile(
      join(output, name + "-diff.png"),
      Buffer.from(difference.png),
    );
  failures.push(
    name +
      (difference.count === null
        ? " (dimensions changed)"
        : ` (${difference.count} changed pixels)`),
  );
}

function start() {
  assert.deepEqual(
    call("create", 28, "campus", "base", 2, "standard", "microsoft worm", 0),
    {},
  );
}

async function visit(context: BrowserContext, path: string) {
  const page = await context.newPage();
  const errors: string[] = [];
  page.on("pageerror", (error) => errors.push(error.message));
  page.setDefaultTimeout(8000);
  await page.goto(origin + path);
  return { page, errors };
}

async function review(layout: string, viewport: ViewportSize, phone: boolean) {
  const context = await browser.newContext({
    viewport,
    deviceScaleFactor: 1,
    isMobile: phone,
    hasTouch: phone,
    reducedMotion: "reduce",
    locale: "en-US",
    timezoneId: "UTC",
  });
  await context.route("**/*", (route) => route.abort());
  await context.routeWebSocket("**/events", (socket) => {
    const lobby = new URL(socket.url()).pathname.includes(lobbyRoom);
    socket.send(JSON.stringify({
      v: 1, type: "ready", scope: lobby ? "lobby" : "match", seat: 1, leaseMs: 600_000,
    }));
  });
  await context.route(origin + "/**", async (route) => {
    const { pathname } = new URL(route.request().url());
    if (pathname === "/api/v1/auth")
      return route.fulfill({ json: { signedIn: false, canCreateRoom: true } });
    if (pathname === "/api/v1/rooms")
      return route.fulfill({ json: { rooms: [], next: null } });
    if (pathname === "/api/v1" + lobbyRoom + "/lobby")
      return route.fulfill({
        json: {
          revision: 2,
          host: true,
          seat: 1,
          started: false,
          config: {
            players: 4,
            map: "outage",
            deck: "base",
            setup: "standard",
            factions: ["microsoft", "ibm", "gnu", "virus"],
            landmarks: 0,
            overlays: 3,
          },
          seats: [
            { claimed: true, ready: true, name: "Guest A12B34" },
            { claimed: true, ready: false, name: "Guest B12C34" },
            { claimed: false, ready: false },
            { claimed: false, ready: false },
          ],
        },
      });
    if (pathname.startsWith("/api/v1" + room + "/")) {
      const seat = 1;
      const view: ChoiceView = call("view", seat);
      const endpoint = pathname.split("/").at(-1);
      if (endpoint === "lobby")
        return route.fulfill({
          json: { started: true, seat, revision: view.revision },
        });
      if (endpoint === "view") return route.fulfill({ json: view });
      if (endpoint === "choices") {
        const {
          revision,
          command,
          prefix = [],
        } = route.request().postDataJSON();
        if (revision !== view.revision)
          return route.fulfill({
            status: 409,
            json: { error: "Stale choices." },
          });
        const probe: ChoiceProbe = (batch) =>
          engineCall(engine, "probe", seat, revision, batch.join("\n"));
        return route.fulfill({
          json: command
            ? legalChoices(view, command, prefix, probe)
            : actionMenu(view, probe),
        });
      }
    }
    if (pathname.startsWith("/api/"))
      return route.fulfill({
        status: 404,
        json: { error: "Unknown visual fixture endpoint." },
      });
    const path = resolve(
      dist,
      "." + (extname(pathname) ? pathname : "/index.html"),
    );
    const fromRoot = relative(dist, path);
    assert(!isAbsolute(fromRoot) && !fromRoot.startsWith(".."));
    return route.fulfill({ path, contentType: types[extname(path)] });
  });
  try {
    const home = await visit(context, "/");
    await home.page.getByRole("button", { name: "Create room" }).waitFor();
    await screen(home.page, layout + "-home");
    await home.page.getByLabel("Notifications, 0 pending").click();
    await home.page.getByText("No notifications", { exact: false }).waitFor();
    await screen(home.page, layout + "-home-notifications");
    assert.deepEqual(home.errors, []);
    await home.page.close();

    const lobby = await visit(context, lobbyRoom);
    await lobby.page.getByRole("heading", { name: "Match settings" }).waitFor();
    // New lobby controls and seat indicators have their own integration checks.
    await lobby.page.addStyleTag({
      content: ".seat-you, [data-async-option] { display: none; }",
    });
    await screen(lobby.page, layout + "-lobby");
    assert.deepEqual(lobby.errors, []);
    await lobby.page.close();

    start();
    const setup = await visit(context, room);
    await setup.page.locator(".match-shell[data-revision]").waitFor();
    await screen(setup.page, layout + "-setup");
    if (phone) {
      await setup.page.getByRole("button", { name: /^Match menu/ }).click();
      await setup.page
        .getByRole("tab", { name: "Actions", exact: true })
        .click();
    }
    await setup.page
      .locator('[data-open-action="setup-microsoft"]:enabled')
      .click();
    await setup.page
      .locator(".legal-site[data-next-option]")
      .first()
      .waitFor()
      .catch(async (cause) => {
        const details = await setup.page.locator(".match-shell").innerText();
        throw new Error([layout, ...setup.errors, details].join("\n"), {
          cause,
        });
      });
    await screen(setup.page, layout + "-legal-targets");
    assert.deepEqual(setup.errors, []);
    await setup.page.close();

    reachCheckpoint(
      call,
      `
1 setup-microsoft A1 A2 A1 B1
2 setup-worm thief F2
1 end|compile 7 A1|end|end
2 hop B3|end|aid 1 23 4
`,
    );
    const { page, errors } = await visit(context, room);
    await page.locator(".match-shell[data-revision]").waitFor();
    const select = async (tab: string) => {
      if (phone)
        await page.getByRole("button", { name: /^Match menu/ }).click();
      await page.getByRole("tab", { name: tab, exact: true }).click();
    };
    await screen(page, layout + "-board");
    await page
      .getByRole("button", { name: "Info: Clearing A1", exact: true })
      .click();
    await page
      .locator(":popover-open")
      .getByRole("heading", { name: "Expansion slots" })
      .waitFor();
    await screen(page, layout + "-clearing-info");
    await page.keyboard.press("Escape");
    const settings = page.getByRole("button", { name: "Settings" });
    await settings.click();
    await page.getByRole("heading", { name: "Feedback settings" }).waitFor();
    await screen(page, layout + "-settings");
    await settings.click();
    for (const [tab, suffix] of [
      ["Hand", "hand"],
      ["Turn sheet", "turn-sheet"],
      ["Players", "players"],
      ["Modules", "modules"],
      ["Log", "log"],
      ["Help", "help"],
    ]) {
      const wideHand = phone && tab === "Hand";
      // Keep the historical two-column card comparison at a width that fits it.
      // The phone browser test covers the new narrow-card layout and cycling.
      if (wideHand) await page.setViewportSize({ ...viewport, width: 430 });
      await select(tab);
      if (tab === "Players") {
        await page.getByRole("tab", { name: "Microsoft", exact: true }).click();
        await page
          .getByRole("heading", { name: /Microsoft.*Public information/ })
          .waitFor();
      }
      await screen(page, layout + "-" + suffix);
      if (wideHand) await page.setViewportSize(viewport);
      if (tab === "Players") {
        await page.getByRole("tab", { name: /^Worm/ }).click();
        const wormSummary = page
          .getByRole("heading", { name: /Worm · Thief.*Public information/ })
          .locator("..");
        await wormSummary.waitFor();
        // Rack sizing has its own layout check in the browser replay.
        await screen(page, layout + "-worm", wormSummary);
      }
      if (tab === "Modules") {
        const tile = page.locator(
          '.module-tile[data-module="Compiler"][data-owner="Worm"]',
        );
        const info = tile.getByRole("button", { name: "Info: Compiler" });
        await info.click();
        const popover = page.locator(":popover-open");
        await popover.getByText("Worm · Thief", { exact: true }).waitFor();
        await screen(page, layout + "-module-info");
        await page.keyboard.press("Escape");
        await popover.waitFor({ state: "hidden" });
        assert(
          await info.evaluate((element) => element === document.activeElement),
        );
      }
    }
    assert.deepEqual(errors, []);
  } finally {
    await context.close();
  }
}

try {
  if (mode === "capture") await mkdir(reference, { recursive: true });
  await review("desktop", { width: 1440, height: 920 }, false);
  await review("phone", { width: 390, height: 844 }, true);
  assert.deepEqual(failures, [], "Visual differences. See " + output);
  console.log(
    `${mode === "capture" ? "Captured" : "Matched"} ${count} screenshots with Chromium ${browser.version()}.`,
  );
  if (roundingPixels)
    console.log(
      `Ignored isolated antialiasing rounding on ${roundingPixels} pixels across the comparison.`,
    );
} finally {
  await browser.close();
}
