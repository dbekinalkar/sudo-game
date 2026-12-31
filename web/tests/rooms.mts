import assert from "node:assert/strict";
import type { ActionMenu, MatchProjection } from "../client/protocol.ts";
import { readFile, writeFile } from "node:fs/promises";
import { setTimeout as delay } from "node:timers/promises";

const base = new URL(process.argv[2] ?? "http://127.0.0.1:8787");
const phase = process.argv[3];
const statePath = process.argv[4];

function guest(initialCookie = "") {
  let cookie = initialCookie;
  return {
    get cookie() {
      return cookie;
    },
    async call(path: string, body?: unknown, extraHeaders: Record<string, string> = {}) {
      const response = await fetch(new URL(path, base), {
        headers: {
          Cookie: cookie,
          Origin: base.origin,
          "Content-Type": "application/json",
          ...extraHeaders,
        },
        ...(body === undefined
          ? {}
          : { method: "POST", body: JSON.stringify(body) }),
      });
      assert.match(response.headers.get("Cache-Control") ?? "", /no-store/);
      const issued = response.headers.get("Set-Cookie");
      if (issued) {
        assert.match(issued, /; HttpOnly; SameSite=Lax;/);
        assert.equal(issued.includes("; Secure"), base.protocol === "https:");
        cookie = issued.split(";")[0];
      }
      return [response, await response.json()] as const;
    },
  };
}

if (phase === "restore") {
  const saved = JSON.parse(await readFile(statePath, "utf8"));
  const restoredAt = performance.now();
  for (const [index, cookie] of saved.cookies.entries()) {
    const client = guest(cookie);
    const [response, view] = await client.call(saved.endpoint + "/view");
    assert.equal(response.status, 200);
    assert.deepEqual(view, saved.views[index]);
  }
  console.log(
    `Four seats retained their views, hands, and logs after restart (${(performance.now() - restoredAt).toFixed(1)} ms total).`,
  );
} else if (phase === "expiry") {
  const host = guest();
  const [created] = await host.call("/api/v1/rooms", {});
  assert.equal(created.status, 201);
  const room = "/api/v1" + created.headers.get("Location");
  const [, active] = await host.call("/api/v1/rooms");
  assert.equal(active.rooms.length, 1);
  await delay(2200);
  for (const [operation, body] of [
    ["lobby", undefined],
    ["view", undefined],
    ["join", { seat: 2 }],
  ]) {
    const [expired, error] = await host.call(room + "/" + operation, body);
    assert.equal(expired.status, 404);
    assert.match(error.error, /expired/);
  }
  const [, index] = await host.call("/api/v1/rooms");
  assert.deepEqual(index, { rooms: [], next: null });
  console.log("Expired rooms disappear from My rooms and reject invitations.");
} else if (phase === "rate") {
  const guestClient = guest();
  let limited;
  for (let index = 0; index < 15; index++) {
    const [response] = await guestClient.call("/api/v1/rooms", {});
    if (response.status === 429) {
      limited = response;
      break;
    }
    assert.equal(response.status, 201);
  }
  assert(limited, "Room creation should be throttled");
  assert.equal(limited.headers.get("Retry-After"), "60");
  console.log("The local Worker rejected excess room creation.");
} else {
  const clients = Array.from({ length: 4 }, () => guest());
  const [host, ...others] = clients;
  const outsider = guest();
  const creatingAt = performance.now();
  const [create] = await host.call("/api/v1/rooms", {});
  const createMs = performance.now() - creatingAt;
  assert.equal(create.status, 201);
  const endpoint = "/api/v1" + create.headers.get("Location");
  const call = async (client: ReturnType<typeof guest>, operation: string, body?: unknown, expected = 200) => {
    const [response, value] = await client.call(
      endpoint + "/" + operation,
      body,
    );
    assert.equal(response.status, expected, JSON.stringify(value));
    return value;
  };
  const expansion = phase === "save-expansion";
  const config = {
    players: 4,
    map: "campus",
    deck: "base",
    setup: "standard",
    factions: expansion
      ? ["aws", "att", "spacex", "crowdstrike"]
      : ["microsoft", "ibm", "gnu", "virus"],
    landmarks: 0,
  };
  await call(host, "configure", config);
  await call(others[2], "join", { seat: 4 });
  const unclaimed = await call(outsider, "lobby");
  assert.equal(unclaimed.seat, 0);
  await call(outsider, "ready", { ready: true }, 403);
  await call(others[0], "join", { seat: 2 });
  await call(others[1], "join", { seat: 3 });
  const blockedHeaders: Record<string, string>[] = [
    { Origin: "https://cross-site.example" },
    { Origin: "null" },
    { "Sec-Fetch-Site": "cross-site" },
  ];
  for (const headers of blockedHeaders) {
    const [blocked] = await host.call(
      endpoint + "/ready",
      { ready: true },
      headers,
    );
    assert.equal(blocked.status, 403);
    const [blockedView] = await host.call(
      endpoint + "/lobby",
      undefined,
      headers,
    );
    assert.equal(blockedView.status, 403);
  }
  await call(outsider, "join", { seat: 4 }, 409);
  await call(others[0], "configure", config, 403);
  await call(host, "start", {}, 409);
  await Promise.all(
    clients.map((client) => call(client, "ready", { ready: true })),
  );
  await call(host, "start", {});
  await call(outsider, "view", undefined, 403);
  const initial: MatchProjection[] = await Promise.all(
    clients.map((client) => call(client, "view")),
  );
  const cards = new Set();
  for (const [index, view] of initial.entries()) {
    assert.equal(view.seat, index + 1);
    assert.equal(view.hand.length, 3);
    assert.equal(view.revision, 0);
    assert.equal(view.players.length, 4);
    assert.equal(view.nodes.length, 12);
    assert.equal(Object.hasOwn(view, "seed"), false);
    for (const card of view.hand) {
      assert(!cards.has(card.id));
      cards.add(card.id);
    }
  }
  const placement = initial.find((view) => view.commands.startsWith("setup-"));
  assert(placement);
  const actorClient = clients[placement.seat - 1];
  const observer = clients[placement.seat % 4];
  const revision = placement.revision;
  const options: ActionMenu = await call(actorClient, "choices", { revision });
  assert(options.actions.some((action) => action.startsWith("setup-")));
  assert.deepEqual((await call(observer, "choices", { revision })).actions, []);
  await call(outsider, "choices", { revision }, 403);
  await call(actorClient, "choices", { revision: revision + 1 }, 409);

  const commands: Record<string, string[]> = {
    "setup-microsoft": ["A1", "A2", "A1", "B1"],
    "setup-ibm": ["D3", "compiler"],
    "setup-gnu": [],
    "setup-virus": ["D1", "Compute"],
  };
  const command = placement.commands.split(" ")[0];
  const actor = clients[placement.seat - 1];
  const other = clients[placement.seat % 4];
  let args = commands[command];
  if (expansion) {
    args = [];
    for (;;) {
      const guided = await call(actor, "choices", {
        revision,
        command,
        prefix: args,
      });
      if (guided.complete) break;
      assert(guided.options.length);
      args.push(guided.options[0].value);
    }
  }
  const payload = {
    id: "placement",
    revision: 0,
    command,
    args,
  };
  await call(other, "action", payload, 422);
  await call(outsider, "action", { ...payload, seat: placement.seat }, 403);
  // Simulates an accepted request whose acknowledgment was lost. Both
  // deliveries must return the same acknowledgment and commit one frame.
  const actingAt = performance.now();
  const results = await Promise.all([
    call(actor, "action", payload),
    call(actor, "action", payload),
  ]);
  const actionMs = performance.now() - actingAt;
  assert.deepEqual(results, [{ revision: 1 }, { revision: 1 }]);
  await call(actor, "action", { ...payload, id: "stale" }, 409);
  await call(
    actor,
    "action",
    { ...payload, command: "undo", revision: 1 },
    400,
  );
  const views = await Promise.all(
    clients.map((client) => call(client, "view")),
  );
  for (const view of views) assert.equal(view.revision, 1);
  if (phase === "save" || expansion) {
    assert(statePath, "Supply a path for the restart fixture");
    await writeFile(
      statePath,
      JSON.stringify({
        endpoint,
        cookies: clients.map((client) => client.cookie),
        views,
      }),
      { mode: 0o600 },
    );
  }
  console.log(
    `Four guest seats, scoped views, host controls, concurrent retry, and stale rejection passed. Create ${createMs.toFixed(1)} ms. Action and duplicate ${actionMs.toFixed(1)} ms.`,
  );
}
