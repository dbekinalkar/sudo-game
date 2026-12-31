import assert from "node:assert/strict";
import { setTimeout as delay } from "node:timers/promises";
import type { BrowserContext, WebSocketRoute } from "playwright-core";
import type { MatchProjection } from "../client/protocol.ts";
import { chromium } from "playwright-core";

const origin = new URL(process.argv[2]).origin;
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
});

async function waitFor<T>(check: () => T | undefined | false, description: string) {
  const deadline = Date.now() + 8_000;
  while (Date.now() < deadline) {
    const value = check();
    if (value) return value;
    await delay(25);
  }
  assert.fail(description);
}

try {
  const host = await browser.newContext();
  const guest = await browser.newContext();
  const outsider = await browser.newContext();
  const post = (context: BrowserContext, path: string, data: Record<string, unknown>) =>
    context.request.post(origin + path, { data, headers: { Origin: origin } });
  const created = await post(host, "/api/v1/rooms", {});
  assert.equal(created.status(), 201);
  const path = created.headers().location;
  const room = "/api/v1" + path;
  if (process.argv[3] === "expiry") {
    const page = await host.newPage();
    await page.goto(origin + "/");
    const observed = await page.evaluate(
      (path) =>
        new Promise((resolve, reject) => {
          const socket = new WebSocket(path);
          const timeout = setTimeout(
            () => reject(new Error("Room did not close its socket on expiry")),
            8_000,
          );
          let ready = false;
          socket.onmessage = ({ data }) => {
            ready = JSON.parse(data).type === "ready";
          };
          socket.onclose = ({ code }) => {
            clearTimeout(timeout);
            resolve({ ready, code });
          };
        }),
      room + "/events",
    );
    assert.deepEqual(observed, { ready: true, code: 4004 });
    assert.equal(
      (await host.request.get(origin + room + "/lobby")).status(),
      404,
    );
    console.log("Room expiry closed its live subscription.");
  } else {
    const lobby = await guest.request.get(origin + room + "/lobby");
    assert.equal(lobby.headers()["x-sudo-room-events"], "1");
    const requestEvents = (headers: Record<string, string>) =>
      host.request.get(origin + room + "/events", { headers });
    assert.equal((await requestEvents({})).status(), 403);
    assert.equal(
      (await requestEvents({ Origin: "https://other.example" })).status(),
      403,
    );
    assert.equal((await requestEvents({ Origin: origin })).status(), 426);

    const page = await guest.newPage();
    let socketRoute: WebSocketRoute | undefined;
    let allowSocket = true;
    await page.routeWebSocket("**/events", (socket) => {
      if (!allowSocket) {
        void socket.close({ code: 1012 });
        return;
      }
      socketRoute = socket;
      socket.connectToServer().onMessage((data) => {
        frames.push(JSON.parse(data.toString()));
        socket.send(data);
      });
    });
    const frames: { type: string; revision?: number; scope?: string; seat?: number }[] = [];
    let snapshotReads = 0;
    page.on("request", (request) => {
      const path = new URL(request.url()).pathname;
      if (path === room + "/view" || path === room + "/lobby") snapshotReads++;
    });

    const observer = await outsider.newPage();
    await observer.goto(origin + "/");
    const guestLobbyClosed = observer.evaluate(
      (path) =>
        new Promise((resolve, reject) => {
          const socket = new WebSocket(path);
          socket.onmessage = ({ data }) => {
            const event = JSON.parse(data);
            if (
              event.scope !== "lobby" ||
              (event.type === "ready" && event.seat !== 0)
            )
              reject(
                new Error(
                  "An open-invite socket received match or member data.",
                ),
              );
            if (event.type === "ready")
              document.body.dataset.inviteSubscribed = "true";
          };
          socket.onclose = ({ code }) => resolve(code);
        }),
      room + "/events",
    );
    void guestLobbyClosed.catch(() => {});
    await observer.locator('body[data-invite-subscribed="true"]').waitFor();

    await page.goto(origin + path);
    await waitFor(
      () => frames.some((f) => f.type === "ready" && f.seat === 0),
      "Open invite did not subscribe",
    );
    const claim = page.getByRole("button", { name: "Claim seat 2" });
    await claim.click();
    await waitFor(
      () => frames.some((f) => f.type === "ready" && f.seat === 2),
      "Claim did not replace the lobby subscription",
    );
    assert((await post(host, room + "/ready", { ready: true })).ok());
    await page
      .getByRole("listitem")
      .filter({ hasText: /^Seat 1 .*Ready/ })
      .waitFor();
    await page.getByRole("button", { name: "Ready", exact: true }).click();
    const ready = await host.request.get(origin + room + "/lobby");
    // The browser can still be completing its ready request when the HTTP
    // snapshot is fetched. Use the rendered state as the commit barrier.
    await page.getByRole("button", { name: "Stop being ready" }).waitFor();
    const prior = (await ready.json()).revision;
    assert((await post(host, room + "/start", {})).ok());
    assert.equal(await guestLobbyClosed, 4003);
    await page.locator('.match-shell[data-revision="0"]').waitFor();
    assert(prior > 0);
    assert(
      frames.some(
        (f) => f.type === "changed" && f.scope === "match" && f.revision === 0,
      ),
    );

    const blocked = await observer.evaluate(
      (path) =>
        new Promise((resolve) => {
          const socket = new WebSocket(path);
          socket.onmessage = () => resolve(false);
          socket.onclose = () => resolve(true);
        }),
      room + "/events",
    );
    assert.equal(blocked, true);
    const seatView = async (context: BrowserContext): Promise<MatchProjection> =>
      (await context.request.get(origin + room + "/view")).json();
    const [first, second] = await Promise.all([
      seatView(host),
      seatView(guest),
    ]);
    assert.equal(first.seat, 1);
    assert.equal(second.seat, 2);
    assert(
      first.hand.every((card) =>
        second.hand.every((other) => other.id !== card.id),
      ),
    );

    await page.bringToFront();
    // Foregrounding is allowed to reconcile once before the idle measurement.
    await delay(250);
    const beforeIdle = snapshotReads;
    await delay(2400);
    assert.equal(snapshotReads, beforeIdle, "Connected match still polls");

    const actions: Record<string, string[]> = {
      "setup-microsoft": ["A1", "A2", "A1", "B1"],
      "setup-ibm": ["D3", "compiler"],
    };
    const placement = first.commands.startsWith("setup-") ? first : second;
    const actor = placement.seat === 1 ? host : guest;
    const command = placement.commands.split(" ")[0];
    const action = {
      id: "placement",
      revision: 0,
      command,
      args: actions[command],
    };
    const rejected = await post(actor, room + "/action", {
      ...action,
      revision: 99,
    });
    assert.equal(rejected.status(), 409);
    let oldSnapshotHeld = false;
    const releaseSnapshot = Promise.withResolvers<void>();
    await page.route(
      "**/view",
      async (route) => {
        const response = await route.fetch();
        const snapshot = await response.json();
        assert.equal(snapshot.revision, 0);
        oldSnapshotHeld = true;
        await releaseSnapshot.promise;
        await route.fulfill({ response });
      },
      { times: 1 },
    );
    await page.evaluate(() => window.dispatchEvent(new Event("online")));
    await waitFor(() => oldSnapshotHeld, "Foreground refresh did not start");
    const accepted = await post(actor, room + "/action", action);
    assert.deepEqual(await accepted.json(), { revision: 1 });
    await waitFor(
      () =>
        frames.some(
          (f) =>
            f.type === "changed" && f.revision === 1 && f.scope === "match",
        ),
      "Notice did not arrive during the old HTTP snapshot",
    );
    releaseSnapshot.resolve();
    await page.locator('.match-shell[data-revision="1"]').waitFor();
    const retry = await post(actor, room + "/action", action);
    assert.deepEqual(await retry.json(), { revision: 1 });
    assert.deepEqual(
      frames.filter((f) => f.type === "changed" && f.scope === "match"),
      [
        { v: 1, type: "changed", scope: "match", revision: 0 },
        { v: 1, type: "changed", scope: "match", revision: 1 },
      ],
    );
    const beforeDuplicate = snapshotReads;
    assert(socketRoute);
    socketRoute.send(
      JSON.stringify({ v: 1, type: "changed", scope: "match", revision: 1 }),
    );
    socketRoute.send(
      JSON.stringify({ v: 1, type: "changed", scope: "lobby", revision: 99 }),
    );
    await delay(250);
    assert.equal(
      snapshotReads,
      beforeDuplicate,
      "Obsolete notices triggered a refresh",
    );

    allowSocket = false;
    assert(socketRoute);
    await socketRoute.close({ code: 1012 });
    await page.getByText("Connection interrupted. Reconnecting…").waitFor();
    const beforeDisconnect = snapshotReads;
    const other = placement.seat === 1 ? guest : host;
    const next = await seatView(other);
    const secondCommand = next.commands.split(" ")[0];
    assert(
      (
        await post(other, room + "/action", {
          id: "next-placement",
          revision: 1,
          command: secondCommand,
          args: actions[secondCommand],
        })
      ).ok(),
    );
    const subscriptions = frames.filter((f) => f.type === "ready").length;
    assert.equal(
      await page.locator(".match-shell").getAttribute("data-revision"),
      "1",
    );
    await delay(2400);
    assert.equal(snapshotReads, beforeDisconnect, "Disconnected match polled over HTTP");
    allowSocket = true;
    await waitFor(
      () => frames.filter((f) => f.type === "ready").length > subscriptions,
      "Match did not reconnect its socket",
    );
    await page.locator('.match-shell[data-revision="2"]').waitFor();
    assert.equal((await seatView(guest)).seat, 2);
    assert.equal((await seatView(guest)).revision, 2);

    const secondRoom = await post(host, "/api/v1/rooms", {});
    const secondPath = secondRoom.headers().location;
    const threeSeats = "/api/v1" + secondPath;
    assert.equal(secondRoom.status(), 201);
    assert(
      (
        await post(host, threeSeats + "/configure", {
          players: 3,
          map: "campus",
          deck: "base",
          setup: "standard",
          factions: ["microsoft", "ibm", "gnu"],
          landmarks: 0,
        })
      ).ok(),
    );
    assert((await post(outsider, threeSeats + "/join", { seat: 2 })).ok());
    await page.goto(origin + secondPath);
    await page.getByRole("button", { name: "Claim seat 3" }).click();
    await waitFor(
      () => frames.some((f) => f.type === "ready" && f.seat === 3),
      "Third seat did not subscribe",
    );
    for (const context of [host, outsider, guest])
      assert(
        (await post(context, threeSeats + "/ready", { ready: true })).ok(),
      );
    assert((await post(host, threeSeats + "/start", {})).ok());
    await page.locator('.match-shell[data-revision="0"]').waitFor();
    const thirdSeat = await guest.request.get(origin + threeSeats + "/view");
    assert.equal((await thirdSeat.json()).seat, 3);
    const beforeRestore = frames.filter((f) => f.type === "ready").length;
    await page.evaluate(() => {
      window.dispatchEvent(
        new PageTransitionEvent("pagehide", { persisted: true }),
      );
      window.dispatchEvent(
        new PageTransitionEvent("pageshow", { persisted: true }),
      );
    });
    await waitFor(
      () => frames.filter((f) => f.type === "ready").length > beforeRestore,
      "A restored page did not reopen its subscription",
    );
    assert.equal(
      await page.locator(".match-shell").getAttribute("data-revision"),
      "0",
    );
    console.log(
      "Room events passed origin checks, lobby upgrade, seat privacy, deduplication, and reconnect without polling.",
    );
  }
} finally {
  await browser.close();
}
