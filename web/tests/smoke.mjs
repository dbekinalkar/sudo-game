import assert from "node:assert/strict";
import createEngine from "../dist/engine/sudo_core.mjs";
import { readPreview } from "../site/preview.mjs";

const base = new URL(process.argv[2] ?? "http://127.0.0.1:8787");
const asset = await fetch(new URL("/engine/sudo_core.wasm", base));
assert.equal(asset.status, 200);
assert.match(asset.headers.get("content-type") ?? "", /^application\/wasm\b/);
const wasmBinary = new Uint8Array(await asset.arrayBuffer());
const browserFixture = readPreview(await createEngine({ wasmBinary }));

const server = await fetch(new URL("/api/preview", base));
const local = ["localhost", "127.0.0.1", "[::1]"].includes(base.hostname);
if (local) {
  assert.equal(server.status, 200);
  assert.deepEqual(await server.json(), browserFixture);
} else {
  assert.equal(server.status, 404);
  const previewPage = await fetch(new URL("/preview.html", base));
  assert.equal(previewPage.status, 404);
}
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

console.log(
  "WASM fixture, preview visibility, SPA routing, and API routing passed.",
);
