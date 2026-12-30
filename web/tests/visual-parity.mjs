import assert from "node:assert/strict";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { join, resolve, extname, relative, isAbsolute } from "node:path";
import { fileURLToPath } from "node:url";
import { chromium } from "playwright-core";
import createEngine from "../dist/engine/sudo_core.mjs";
import { engineCall } from "../engine/bridge.mjs";
import { actionMenu, legalChoices } from "../engine/choices.mjs";
import { reachCheckpoint } from "./faction-scenarios.mjs";

const [mode, referenceArg, candidateArg, outputArg] = process.argv.slice(2);
assert(
  ["capture", "compare"].includes(mode) && referenceArg,
  "Usage: node web/tests/visual-parity.mjs capture|compare REFERENCE_DIR [SITE_DIR] [DIFF_DIR]",
);
const reference = resolve(referenceArg);
const dist = resolve(
  candidateArg ?? fileURLToPath(new URL("../dist", import.meta.url)),
);
const output = resolve(outputArg ?? "web/build/visual-diffs");
const origin = "http://sudo-visual.test";
const room = "/rooms/0123456789abcdef0123456789abcdef";
const types = {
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
const call = (name, ...values) =>
  JSON.parse(engineCall(engine, name, ...values));
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
  args: ["--no-sandbox", "--disable-gpu", "--num-raster-threads=1"],
});
const failures = [];
let count = 0;
let roundingPixels = 0;

async function screen(page, name) {
  await page.evaluate(async () => {
    await document.fonts.ready;
    await Promise.all(
      Array.from(document.images, (image) => image.decode().catch(() => {})),
    );
    await new Promise((ready) =>
      requestAnimationFrame(() => requestAnimationFrame(ready)),
    );
  });
  const actual = await page.screenshot({
    animations: "disabled",
    caret: "hide",
    scale: "css",
  });
  const file = name + ".png";
  count++;
  if (mode === "capture") {
    // A baseline is immutable. Use a new directory for an intentional revision.
    await writeFile(join(reference, file), actual, { flag: "wx" });
    return;
  }
  const expected = await readFile(join(reference, file));
  if (actual.equals(expected)) return;
  const difference = await page.evaluate(
    async ([left, right]) => {
      async function pixels(base64) {
        const bitmap = await createImageBitmap(
          await (await fetch("data:image/png;base64," + base64)).blob(),
        );
        const canvas = new OffscreenCanvas(bitmap.width, bitmap.height);
        const context = canvas.getContext("2d", { willReadFrequently: true });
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
          after.image.data.set([255, 0, 120, 255], index);
        } else {
          after.image.data[index + 3] = 70;
        }
      }
      if (!count) return { count };
      after.context.putImageData(after.image, 0, 0);
      const blob = await after.canvas.convertToBlob();
      const png = new Uint8Array(await blob.arrayBuffer());
      return { count, maxDelta, blendPixels, png: Array.from(png) };
    },
    [expected.toString("base64"), actual.toString("base64")],
  );
  if (difference.count === 0) return;
  // Chromium can round the same antialiased edge differently by one level.
  // Limit the exception to isolated rounding noise, not an image percentage.
  if (
    !process.env.SUDO_VISUAL_STRICT &&
    difference.maxDelta <= 2 &&
    difference.blendPixels <= 2 &&
    difference.count <= 64
  ) {
    roundingPixels += difference.count;
    return;
  }
  await mkdir(output, { recursive: true });
  await writeFile(join(output, name + "-expected.png"), expected);
  await writeFile(join(output, name + "-actual.png"), actual);
  if (difference.png)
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

async function visit(context, path) {
  const page = await context.newPage();
  const errors = [];
  page.on("pageerror", (error) => errors.push(error.message));
  page.setDefaultTimeout(8000);
  await page.goto(origin + path);
  return { page, errors };
}

async function review(layout, viewport, phone) {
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
  await context.route(origin + "/**", async (route) => {
    const { pathname } = new URL(route.request().url());
    if (pathname === "/api/v1/auth")
      return route.fulfill({ json: { signedIn: false, canCreateRoom: true } });
    if (pathname === "/api/v1/rooms")
      return route.fulfill({ json: { rooms: [], next: null } });
    if (pathname.startsWith("/api/v1" + room + "/")) {
      const seat = 1;
      const view = call("view", seat);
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
        const probe = (batch) =>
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
    assert.deepEqual(home.errors, []);
    await home.page.close();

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
    await setup.page.locator(".legal-site[data-next-option]").first().waitFor();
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
    const select = async (tab) => {
      if (phone)
        await page.getByRole("button", { name: /^Match menu/ }).click();
      await page.getByRole("tab", { name: tab, exact: true }).click();
    };
    await screen(page, layout + "-board");
    for (const [tab, suffix] of [
      ["Hand", "hand"],
      ["Turn sheet", "turn-sheet"],
      ["Players", "players"],
      ["Modules", "modules"],
      ["Log", "log"],
    ]) {
      await select(tab);
      if (tab === "Players") {
        await page.getByRole("tab", { name: "Microsoft", exact: true }).click();
        await page
          .getByRole("heading", { name: /Microsoft.*Public information/ })
          .waitFor();
      }
      await screen(page, layout + "-" + suffix);
      if (tab === "Players") {
        await page.getByRole("tab", { name: /^Worm/ }).click();
        await page
          .getByRole("heading", { name: /Worm · Thief.*Public information/ })
          .waitFor();
        await screen(page, layout + "-worm");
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
