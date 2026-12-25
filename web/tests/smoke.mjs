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
assert.equal(server.status, 200);
assert.deepEqual(await server.json(), browserFixture);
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
assert.equal(post.status, 405);
assert.equal(post.headers.get("allow"), "GET");

console.log(
  "The static and Worker WASM builds agree. SPA and API routing passed.",
);
