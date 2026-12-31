import assert from "node:assert/strict";
import { readPreview } from "../site/preview.mts";

const base = new URL(process.argv[2] ?? "http://127.0.0.1:8787");
const local = ["localhost", "127.0.0.1", "[::1]"].includes(base.hostname);
const activityProxy = /^\d{17,20}\.discordsays\.com$/.test(base.hostname);
const asset = await fetch(new URL("/engine/sudo_core.wasm", base));
assert.equal(asset.status, 200);
assert.match(asset.headers.get("content-type") ?? "", /^application\/wasm\b/);
const wasmBinary = new Uint8Array(await asset.arrayBuffer());
let browserFixture: unknown;
if (local) {
  const { default: createEngine } = await import("../dist/engine/sudo_core.mjs");
  browserFixture = readPreview(await createEngine({ wasmBinary }));
} else {
  // The JS glue and WASM binary must come from the same deployment.
  const { chromium } = await import("playwright-core");
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_PATH });
  try {
    const page = await browser.newPage();
    const originPage = new URL("/__wasm_smoke", base).href;
    await page.route(originPage, (route) =>
      route.fulfill({ contentType: "text/html", body: "<title>WASM smoke</title>" }),
    );
    await page.goto(originPage);
    browserFixture = await page.evaluate(async () => {
      const { default: createEngine } = await import("/engine/sudo_core.mjs");
      const engine = await createEngine();
      return JSON.parse(engine.UTF8ToString(engine._sudo_preview()));
    });
    if (activityProxy) {
      const proxy = await page.evaluate(async () => {
        const headers = { "X-Sudo-Activity": "1" };
        const [avatar, rooms, exchange] = await Promise.all([
          fetch("/discord-cdn/embed/avatars/0.png"),
          fetch("/api/v1/rooms", { headers }),
          fetch("/api/v1/auth/discord/activity", {
            method: "POST",
            headers: { ...headers, "Content-Type": "application/json" },
            body: "{}",
          }),
        ]);
        return {
          avatar: avatar.headers.get("Content-Type"),
          rooms: rooms.status,
          exchange: exchange.status,
          exchangeError: (await exchange.json()).error,
        };
      });
      assert.match(proxy.avatar ?? "", /^image\/png\b/);
      assert.equal(proxy.rooms, 401);
      // The request must pass the proxy-origin check and reach JSON validation.
      assert.equal(proxy.exchange, 400);
      assert.equal(proxy.exchangeError, "Invalid Discord Activity sign-in request.");
    }
  } finally {
    await browser.close();
  }
}

const server = await fetch(new URL("/api/preview", base));
if (local) {
  assert.equal(server.status, 200);
  assert.deepEqual(await server.json(), browserFixture);
} else {
  assert.equal(server.status, 404);
  const previewPage = await fetch(new URL("/preview.html", base));
  assert.equal(previewPage.status, 404);
}
assert(browserFixture && typeof browserFixture === "object");
assert("players" in browserFixture);
assert("firstSeat" in browserFixture && typeof browserFixture.firstSeat === "number");
assert("deckRemaining" in browserFixture);
assert("handSizes" in browserFixture);
assert.equal(browserFixture.players, 4);
assert.ok(browserFixture.firstSeat >= 1 && browserFixture.firstSeat <= 4);
assert.equal(browserFixture.deckRemaining, 42);
assert.deepEqual(browserFixture.handSizes, [3, 3, 3, 3]);

const navigation = { headers: { Accept: "text/html" } };
const deepLink = await fetch(new URL("/rooms/sample", base), navigation);
assert.equal(deepLink.status, 200);
assert.match(await deepLink.text(), /<title>SUDO<\/title>/);

const missing = await fetch(new URL("/api/missing", base), navigation);
assert.equal(missing.status, 404);
assert.deepEqual(await missing.json(), { error: "Unknown API route" });

const post = await fetch(new URL("/api/preview", base), { method: "POST" });
assert.equal(post.status, local ? 405 : 404);
if (local) assert.equal(post.headers.get("allow"), "GET");

if (process.argv.includes("--invite-only")) {
  const create = await fetch(new URL("/api/v1/rooms", base), {
    method: "POST",
    headers: { Origin: base.origin, "Content-Type": "application/json" },
    body: "{}",
  });
  assert.equal(create.status, 401);
  assert.match((await create.json()).error, /Sign in with Discord/);
}

if (activityProxy) {
  const rejected = await fetch(new URL("/api/v1/auth/discord/activity", base), {
    method: "POST",
    headers: {
      Origin: "https://example.invalid",
      "X-Sudo-Activity": "1",
      "Content-Type": "application/json",
    },
    body: "{}",
  });
  assert.equal(rejected.status, 403);
  assert.equal((await rejected.json()).error, "Origin mismatch.");
  console.log("Discord avatar mapping, anonymous room gate, and API write origin passed.");
}

console.log(
  "WASM fixture, preview visibility, SPA routing, and API routing passed.",
);
