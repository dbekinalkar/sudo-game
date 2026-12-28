import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { once } from "node:events";
import { mkdtemp, readdir, rm } from "node:fs/promises";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { convertV4MiniflareOptions, Miniflare } from "miniflare";
import { chromium } from "playwright-core";

const web = fileURLToPath(new URL("..", import.meta.url));
const directory = await mkdtemp(join(tmpdir(), "sudo-discord-check-"));
const callback = "/api/v1/auth/discord/callback";
const clientId = "123456789012345678";
const accountId = "234567890123456789";
const unknownId = "345678901234567890";
const avatar = "a_1234567890abcdef1234567890abcdef";
const activityOrigin = `https://${clientId}.discordsays.com`;
const activityInstance = "i-test-activity";
const avatars = new Map([
  [accountId, avatar],
  [unknownId, avatar],
]);
const usernames = new Map([
  [accountId, "campus.host"],
  [unknownId, "network.guest"],
]);
const codes = new Map();
let worker, browser, origin, room, privateView;
let exchanges = 0;

async function start(
  port,
  { discordOnly = false, allowlist = "", localGuestHosts = false, activity = false } = {},
) {
  const wasm = (await readdir(directory)).find((file) =>
    file.endsWith(".wasm"),
  );
  return new Miniflare(
    convertV4MiniflareOptions({
      host: "127.0.0.1",
      port,
      compatibilityDate: "2026-12-24",
      modulesRoot: directory,
      modules: [
        { type: "ESModule", path: join(directory, "index.js") },
        { type: "CompiledWasm", path: join(directory, wasm) },
      ],
      durableObjects: {
        ROOMS: { className: "Room", useSQLite: true },
        ACCOUNTS: { className: "Accounts", useSQLite: true },
      },
      resourcePersistencePath: join(directory, "state"),
      ratelimits: {
        ROOM_CREATION_LIMIT: {
          namespace_id: "73630",
          simple: { limit: 12, period: 60 },
        },
        GUEST_REQUEST_LIMIT: {
          namespace_id: "73631",
          simple: { limit: 300, period: 60 },
        },
      },
      assets: {
        directory: join(web, "dist"),
        run_worker_first: ["/api", "/api/*"],
        routerConfig: { has_user_worker: true },
        assetConfig: { not_found_handling: "single-page-application" },
      },
      bindings: {
        DISCORD_CLIENT_ID: clientId,
        DISCORD_CLIENT_SECRET: "test-credential",
        DISCORD_REDIRECT_URI: origin + callback,
        DISCORD_ACTIVITY_ENABLED: String(activity),
        DISCORD_ACTIVITY_BOT_TOKEN: "test-bot",
        STAGING_DISCORD_ONLY: String(discordOnly),
        STAGING_DISCORD_IDS: allowlist,
        LOCAL_GUEST_HOSTS: String(localGuestHosts),
      },
      async outboundService(request) {
        const url = new URL(request.url);
        assert.equal(url.origin, "https://discord.com");
        if (url.pathname === "/api/v10/oauth2/token") {
          exchanges++;
          const body = new URLSearchParams(await request.text());
          assert.equal(body.get("client_id"), clientId);
          assert.equal(body.get("client_secret"), "test-credential");
          assert.equal(body.get("grant_type"), "authorization_code");
          const grant = codes.get(body.get("code"));
          if (!grant) return new Response(null, { status: 400 });
          codes.delete(body.get("code"));
          if (grant.challenge) {
            assert.equal(body.get("redirect_uri"), origin + callback);
            assert.equal(
              createHash("sha256")
                .update(body.get("code_verifier"))
                .digest("base64url"),
              grant.challenge,
            );
          } else {
            assert.equal(body.has("redirect_uri"), false);
            assert.equal(body.has("code_verifier"), false);
          }
          return Response.json({ access_token: grant.id });
        }
        if (url.pathname.startsWith(`/api/v10/applications/${clientId}/activity-instances/`)) {
          assert.equal(request.headers.get("Authorization"), "Bot test-bot");
          if (!url.pathname.endsWith(`/${activityInstance}`))
            return new Response(null, { status: 404 });
          return Response.json({
            application_id: clientId,
            instance_id: activityInstance,
            users: [accountId],
          });
        }
        assert.equal(url.pathname, "/api/v10/users/@me");
        const id = request.headers.get("Authorization").replace("Bearer ", "");
        return Response.json({
          id,
          username: usernames.get(id),
          avatar: avatars.get(id) ?? null,
        });
      },
    }),
  );
}

function api(context, path, data, options = {}) {
  return context.request.fetch(origin + path, {
    maxRedirects: 0,
    ...(data === undefined
      ? {}
      : { method: "POST", data, headers: { Origin: origin } }),
    ...options,
  });
}

function authorize(url, id) {
  const params = new URL(url).searchParams;
  assert.equal(params.get("scope"), "identify");
  assert.equal(params.get("code_challenge_method"), "S256");
  const redirect = new URL(params.get("redirect_uri"));
  redirect.searchParams.set("iss", "https://discord.com");
  redirect.searchParams.set("state", params.get("state"));
  if (id === "cancel") {
    redirect.searchParams.set("error", "access_denied");
  } else {
    const code = `test-${crypto.randomUUID()}`;
    codes.set(code, { challenge: params.get("code_challenge"), id });
    redirect.searchParams.set("code", code);
  }
  return redirect;
}

async function begin(context, mode, returnTo = room) {
  const response = await api(context, "/api/v1/auth/discord/start", {
    mode,
    returnTo,
  });
  assert.equal(response.status(), 200, await response.text());
  return (await response.json()).authorize;
}

async function finish(context, authorization, id, outcome, returnTo = room) {
  const redirect = authorize(authorization, id);
  const response = await api(
    context,
    redirect.pathname + redirect.search,
    undefined,
    { headers: { "Sec-Fetch-Site": "cross-site" } },
  );
  assert.equal(response.status(), 303);
  assert.equal(response.headers().location, `${returnTo}?discord=${outcome}`);
  return response;
}

async function checkActivityIframe() {
  const context = await browser.newContext();
  const page = await context.newPage();
  codes.set("iframe-code", { id: accountId });
  await context.route(`${activityOrigin}/**`, async (route) => {
    const url = new URL(route.request().url());
    if (url.pathname.startsWith("/discord-cdn/"))
      return route.fulfill({ status: 404 });
    const headers = await route.request().allHeaders();
    // Forward the iframe browser request as Discord's proxy would.
    delete headers.host;
    const response = await fetch(origin + url.pathname + url.search, {
      method: route.request().method(),
      headers,
      body: route.request().postDataBuffer() ?? undefined,
    });
    const forwarded = Object.fromEntries(response.headers);
    for (const key of ["content-encoding", "content-length", "transfer-encoding"])
      delete forwarded[key];
    await route.fulfill({
      status: response.status,
      headers: forwarded,
      body: Buffer.from(await response.arrayBuffer()),
    });
  });
  await context.route("https://discord.com/sudo-activity-test", (route) =>
    route.fulfill({
      contentType: "text/html",
      body: `<script>
        window.addEventListener("message", (event) => {
          if (event.origin !== ${JSON.stringify(activityOrigin)}) return;
          const [opcode, frame] = event.data;
          let reply;
          if (opcode === 0) {
            reply = { cmd: "DISPATCH", evt: "READY", nonce: null,
              data: { v: 1, config: { api_endpoint: "", environment: "test" } } };
          } else if (frame.cmd === "AUTHORIZE" && frame.args.scope.join() === "identify") {
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: { code: "iframe-code" } };
          } else if (frame.cmd === "AUTHENTICATE" && frame.args.access_token === "${accountId}") {
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: {
              access_token: "${accountId}",
              user: { id: "${accountId}", username: "campus.host", discriminator: "0", public_flags: 0 },
              scopes: ["identify"], expires: "2030-01-01T00:00:00Z",
              application: { id: "${clientId}", name: "SUDO", description: "" },
            } };
          }
          if (reply) event.source.postMessage([1, reply], event.origin);
        });
        </script>
        <iframe src="${activityOrigin}/?frame_id=test-frame&instance_id=${activityInstance}&platform=desktop"></iframe>`,
    }),
  );
  try {
    await page.goto("https://discord.com/sudo-activity-test");
    const frame = page.frameLocator("iframe");
    const roomLink = frame.locator(`a.room-row[href="${room}"]`);
    await roomLink.waitFor({ timeout: 12000 }).catch(async (error) => {
      throw new Error(await frame.locator("body").innerText(), { cause: error });
    });
    await roomLink.click();
    await frame
      .getByRole("tab", { name: "Board", exact: true })
      .waitFor({ timeout: 12000 });
    assert.equal(codes.has("iframe-code"), false);
  } finally {
    await context.close();
  }
}

try {
  execFileSync(
    join(web, "node_modules/.bin/wrangler"),
    ["deploy", "--env", "staging", "--dry-run", "--outdir", directory],
    { cwd: web, stdio: "pipe" },
  );
  const server = createServer().listen(0, "127.0.0.1");
  await once(server, "listening");
  const { port } = server.address();
  await new Promise((done) => server.close(done));
  origin = `http://127.0.0.1:${port}`;
  worker = await start(port, { localGuestHosts: true });
  await worker.ready;
  browser = await chromium.launch({
    executablePath: process.env.CHROMIUM_PATH,
  });
  const guest = await browser.newContext();
  const rival = await browser.newContext();
  const recovery = await browser.newContext();
  const unrelated = await browser.newContext();
  const firstTime = await browser.newContext();
  const page = await guest.newPage();
  page.on("pageerror", (error) => console.error(error.message));
  page.on("response", async (response) => {
    if (response.status() >= 500) console.error(await response.text());
  });
  await page.goto(origin);
  await page
    .getByRole("img", { name: "SUDO", exact: true })
    .evaluate((logo) => logo.decode());
  await page
    .getByRole("img", { name: /Four-player SUDO match on Campus/ })
    .evaluate((preview) => preview.decode());
  assert.equal(
    await page.getByRole("button", { name: "Join room" }).count(),
    1,
  );
  assert.equal(
    await page.getByRole("link", { name: "Join by invite" }).count(),
    0,
  );
  const headerBell = page.locator(".site-tools .notice-trigger");
  assert.equal(
    await headerBell.getAttribute("aria-label"),
    "Notifications, 0 pending",
  );
  await headerBell.click();
  await page.getByText("No notifications", { exact: false }).waitFor();
  await headerBell.press("Escape");
  assert.equal(
    await page.locator(".site-tools .account-notice[open]").count(),
    0,
  );
  await page.getByRole("button", { name: "Create room" }).click();
  await page
    .waitForURL("**/rooms/*", { timeout: 5000 })
    .catch(async (error) => {
      throw new Error(await page.locator("body").innerText(), { cause: error });
    });
  room = new URL(page.url()).pathname;
  const roomApi = `/api/v1${room}`;
  assert.equal(
    (await api(rival, `${roomApi}/join`, { seat: 2 })).status(),
    200,
  );
  assert.equal(
    (await api(guest, `${roomApi}/ready`, { ready: true })).status(),
    200,
  );
  assert.equal(
    (await api(rival, `${roomApi}/ready`, { ready: true })).status(),
    200,
  );
  assert.equal((await api(guest, `${roomApi}/start`, {})).status(), 200);
  const guestSeats = (await (await api(guest, `${roomApi}/lobby`)).json())
    .seats;
  assert.match(guestSeats[0].name, /^Guest [A-F0-9]{6}$/);
  assert.notEqual(guestSeats[0].name, guestSeats[1].name);
  const view = async (context) => {
    const response = await api(context, `${roomApi}/view`);
    assert.equal(response.status(), 200);
    assert.equal(response.headers()["cache-control"], "no-store");
    return response.json();
  };
  privateView = await view(guest);
  assert.equal(privateView.seat, 1);
  assert.equal((await view(rival)).seat, 2);
  assert.equal((await api(recovery, `${roomApi}/view`)).status(), 403);
  assert.equal(
    (
      await api(recovery, "/api/v1/auth/discord/start", {
        mode: "link",
        returnTo: room,
      })
    ).status(),
    403,
  );
  assert.equal(
    (
      await api(rival, "/api/v1/auth/discord/start", {
        mode: "link",
        returnTo: "//discord.com",
      })
    ).status(),
    400,
  );
  assert.equal(
    (
      await api(
        rival,
        "/api/v1/auth/discord/start",
        {},
        { headers: { Origin: "https://example.org" } },
      )
    ).status(),
    403,
  );

  const cancelled = await begin(rival, "link");
  await finish(rival, cancelled, "cancel", "cancelled");
  assert.equal(exchanges, 0);
  const stolen = authorize(await begin(rival, "link"), accountId);
  const rejected = await api(recovery, stolen.pathname + stolen.search);
  assert.equal(rejected.headers().location, "/?discord=expired");
  assert.equal(exchanges, 0);
  const mismatched = await begin(rival, "link");
  const wrongIssuer = authorize(mismatched, accountId);
  wrongIssuer.searchParams.set("iss", "https://example.org");
  assert.equal(
    (await api(rival, wrongIssuer.pathname + wrongIssuer.search)).headers()
      .location,
    `${room}?discord=failed`,
  );
  assert.equal(exchanges, 0);
  await finish(
    firstTime,
    await begin(firstTime, "signin", "/"),
    unknownId,
    "signed-in",
    "/",
  );
  const firstStatus = await (await api(firstTime, "/api/v1/auth")).json();
  assert.equal(firstStatus.signedIn, true);
  assert.equal(firstStatus.guest, false);
  assert.equal(firstStatus.discordId, unknownId);
  assert.equal(firstStatus.discordUsername, "network.guest");
  assert.equal(
    firstStatus.discordAvatar,
    `https://cdn.discordapp.com/avatars/${unknownId}/${avatar}.webp?size=64`,
  );
  assert.equal((await api(firstTime, `${roomApi}/view`)).status(), 403);
  const firstRoom = await api(firstTime, "/api/v1/rooms", {});
  assert.equal(firstRoom.status(), 201);
  assert.equal((await firstRoom.json()).host, true);
  const firstDesk = await firstTime.newPage();
  await firstDesk.goto(origin + "/?discord=signed-in");
  await firstDesk.getByRole("heading", { name: "My rooms" }).waitFor();
  assert.equal(new URL(firstDesk.url()).pathname, "/my-rooms");
  await firstDesk
    .getByRole("status")
    .filter({ hasText: "Signed in with Discord." })
    .waitFor();
  await firstDesk
    .locator(`a.room-row[href="${firstRoom.headers().location}"]`)
    .waitFor();
  assert.equal(
    await firstDesk.locator(`a.room-row[href="${room}"]`).count(),
    0,
  );
  await firstDesk.locator(".site-tools .account-menu summary").click();
  await firstDesk.getByText("network.guest", { exact: true }).waitFor();
  assert.equal(
    await firstDesk
      .locator(".account-menu .discord-avatar")
      .getAttribute("src"),
    firstStatus.discordAvatar,
  );
  assert.equal(
    await firstDesk.getByRole("button", { name: "Unlink Discord" }).count(),
    0,
  );
  assert.equal(
    await firstDesk.getByText(unknownId, { exact: true }).count(),
    0,
  );
  assert.equal(
    await firstDesk.getByRole("link", { name: "Home", exact: true }).count(),
    0,
  );
  assert.equal(
    (
      await api(unrelated, "/api/v1/auth/discord/start", {
        mode: "refresh",
        returnTo: "/",
      })
    ).status(),
    401,
  );
  await finish(
    firstTime,
    await begin(firstTime, "refresh", "/"),
    accountId,
    "profile-mismatch",
    "/",
  );
  assert.equal(
    (await (await api(firstTime, "/api/v1/auth")).json()).discordAvatar,
    firstStatus.discordAvatar,
  );
  await firstDesk.route("https://discord.com/oauth2/authorize?**", (route) =>
    route.fulfill({
      status: 302,
      headers: { location: authorize(route.request().url(), unknownId).href },
    }),
  );
  avatars.delete(unknownId);
  await firstDesk
    .getByRole("button", { name: "Refresh Discord profile" })
    .click();
  await firstDesk
    .getByRole("status")
    .filter({ hasText: "Discord profile refreshed." })
    .waitFor();
  assert.equal(
    await firstDesk.locator(".notice-badge:visible").textContent(),
    "2",
  );
  await firstDesk.getByRole("button", { name: "Dismiss" }).first().click();
  assert.equal(
    await firstDesk.locator(".notice-badge:visible").textContent(),
    "1",
  );
  assert.equal(
    (await (await api(firstTime, "/api/v1/auth")).json()).discordAvatar,
    `https://cdn.discordapp.com/embed/avatars/${(BigInt(unknownId) >> 22n) % 6n}.png`,
  );
  assert.equal(
    (await (await api(firstTime, "/api/v1/auth")).json()).discordId,
    unknownId,
  );
  await firstDesk.getByRole("link", { name: "Public lobbies" }).click();
  await firstDesk.getByRole("heading", { name: "Public lobbies" }).waitFor();
  await firstDesk.close();

  await page.reload();
  await page.getByRole("tab", { name: "Help" }).click();
  await page
    .locator("main summary")
    .filter({ hasText: /^Account$/ })
    .click();
  await page.route("https://discord.com/oauth2/authorize?**", (route) =>
    route.fulfill({
      status: 302,
      headers: { location: authorize(route.request().url(), accountId).href },
    }),
  );
  await page.getByRole("button", { name: "Sign in with Discord" }).click();
  await page
    .getByRole("status")
    .filter({ hasText: "Discord linked. Your seat stays yours." })
    .waitFor();
  await page.getByRole("button", { name: "Dismiss" }).click();
  const matchBell = page.locator(".match-nav .notice-trigger");
  assert.equal(
    await matchBell.getAttribute("aria-label"),
    "Notifications, 0 pending",
  );
  await page
    .locator(".match-nav")
    .getByText("No notifications", { exact: false })
    .waitFor();
  await matchBell.press("Escape");
  assert.equal(
    await page.locator(".match-nav .account-notice[open]").count(),
    0,
  );
  assert.deepEqual(await view(guest), privateView);
  const namedSeats = (await (await api(guest, `${roomApi}/lobby`)).json())
    .seats;
  assert.equal(namedSeats[0].name, "campus.host");
  assert.equal(namedSeats[1].name, guestSeats[1].name);
  assert.equal(
    (await guest.cookies()).find(({ name }) => name === "sudo_account")
      .httpOnly,
    true,
  );

  const duplicate = await begin(rival, "link");
  await finish(rival, duplicate, accountId, "conflict");
  assert.equal((await view(rival)).seat, 2);
  await finish(rival, await begin(rival, "signin"), accountId, "signed-in");
  assert.deepEqual(await view(rival), privateView);
  assert.equal((await api(rival, "/api/v1/auth/signout", {})).status(), 204);
  assert.equal((await view(rival)).seat, 2);
  usernames.set(accountId, "campus.admin");
  const state = await begin(recovery, "signin");
  const redirect = authorize(state, accountId);
  const pending = await recovery.cookies();
  const recovered = await api(recovery, redirect.pathname + redirect.search);
  assert.equal(recovered.headers().location, `${room}?discord=signed-in`);
  assert.deepEqual(await view(recovery), privateView);
  assert.equal(
    (await (await api(recovery, "/api/v1/auth")).json()).discordUsername,
    "campus.admin",
  );
  const tracked = await (await api(recovery, "/api/v1/rooms")).json();
  assert.deepEqual(
    tracked.rooms.map(({ id, seat, started }) => [
      `/rooms/${id}`,
      seat,
      started,
    ]),
    [[room, 1, true]],
  );
  assert.deepEqual(await (await api(unrelated, "/api/v1/rooms")).json(), {
    rooms: [],
    next: null,
  });
  await unrelated.addCookies(pending);
  const previousExchanges = exchanges;
  assert.equal(
    (await api(unrelated, redirect.pathname + redirect.search)).headers()
      .location,
    "/?discord=expired",
  );
  assert.equal(exchanges, previousExchanges);

  await worker.dispose();
  worker = await start(port);
  await worker.ready;
  assert.equal((await api(rival, "/api/v1/rooms", {})).status(), 401);
  assert.equal((await api(unrelated, "/api/v1/rooms", {})).status(), 401);
  const guestHome = await unrelated.newPage();
  await guestHome.goto(origin);
  await guestHome
    .getByRole("heading", { name: "Take control of the network" })
    .waitFor();
  assert.equal(
    await guestHome.getByRole("button", { name: "Create room" }).count(),
    0,
  );
  await guestHome.close();
  assert.deepEqual(await view(recovery), privateView);
  assert.equal((await api(recovery, "/api/v1/auth/signout", {})).status(), 204);
  assert.equal((await api(recovery, `${roomApi}/view`)).status(), 403);
  await finish(
    recovery,
    await begin(recovery, "signin"),
    accountId,
    "signed-in",
  );
  assert.deepEqual(await view(recovery), privateView);
  await worker.dispose();
  worker = await start(port, { discordOnly: true });
  await worker.ready;
  assert.equal((await api(recovery, `${roomApi}/view`)).status(), 403);
  await worker.dispose();
  worker = await start(port, { discordOnly: true, allowlist: accountId, activity: true });
  await worker.ready;
  assert.equal((await api(firstTime, "/api/v1/rooms", {})).status(), 403);
  assert.equal((await api(firstTime, "/api/v1/rooms")).status(), 403);
  await finish(
    unrelated,
    await begin(unrelated, "signin"),
    unknownId,
    "not-allowed",
  );
  assert(
    !(await unrelated.cookies()).some(({ name }) => name === "sudo_account"),
  );
  assert.equal((await api(rival, `${roomApi}/lobby`)).status(), 401);
  assert.equal(
    (await api(rival, `${roomApi}/join`, { seat: 2 })).status(),
    401,
  );
  assert.equal((await api(unrelated, "/api/v1/rooms", {})).status(), 401);
  assert.equal((await api(unrelated, "/api/v1/rooms")).status(), 401);
  assert.deepEqual(await view(recovery), privateView);
  const resume = await api(recovery, "/api/v1/auth/discord/start", {
    mode: "signin",
    returnTo: room,
  });
  assert.deepEqual(await resume.json(), { resume: true });
  assert(
    (await recovery.cookies()).some(
      ({ name, value }) => name === "sudo_stage" && value === "1",
    ),
  );
  assert.equal((await api(recovery, "/api/v1/auth/signout", {})).status(), 204);
  assert(!(await recovery.cookies()).some(({ name }) => name === "sudo_stage"));
  assert.equal((await api(recovery, `${roomApi}/view`)).status(), 401);
  await finish(
    recovery,
    await begin(recovery, "signin"),
    accountId,
    "signed-in",
  );
  assert.deepEqual(await view(recovery), privateView);
  assert.equal((await api(recovery, "/api/v1/rooms", {})).status(), 201);
  const activityApi = (path, { body, cookie, headers = {} } = {}) =>
    fetch(origin + path, {
      method: body === undefined ? "GET" : "POST",
      headers: {
        Origin: activityOrigin,
        "X-Sudo-Activity": "1",
        ...(body === undefined ? {} : { "Content-Type": "application/json" }),
        ...(cookie ? { Cookie: cookie } : {}),
        ...headers,
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
  const exchange = (code, instance = activityInstance, headers) =>
    activityApi("/api/v1/auth/discord/activity", { body: { code, instance }, headers });
  codes.set("approved", { id: accountId });
  codes.set("blocked", { id: unknownId });
  codes.set("wrong-instance", { id: accountId });
  assert.equal((await exchange("approved", activityInstance, { Origin: origin })).status, 403);
  for (const response of [
    await exchange("blocked"),
    await exchange("wrong-instance", "another-instance"),
  ]) {
    assert.equal(response.status, 403);
    assert.equal(response.headers.has("Set-Cookie"), false);
  }
  const activityLogin = await exchange("approved");
  assert.equal(activityLogin.status, 200, await activityLogin.clone().text());
  assert.deepEqual(await activityLogin.json(), { accessToken: accountId });
  const sessionCookie = activityLogin.headers.get("Set-Cookie");
  assert.match(sessionCookie, /^sudo_activity=[0-9a-f]{64};/);
  assert(sessionCookie.includes(`Domain=${new URL(activityOrigin).hostname}`));
  assert.match(sessionCookie, /HttpOnly; Secure; SameSite=None; Partitioned/);
  const cookie = sessionCookie.split(";")[0];
  const activityProfile = await (await activityApi("/api/v1/auth", { cookie })).json();
  assert.equal(activityProfile.discordAvatar, `/discord-cdn/avatars/${accountId}/${avatar}.webp?size=64`);
  assert.equal(activityProfile.discord, false);
  const activityView = await activityApi(`${roomApi}/view`, { cookie });
  assert.equal(activityView.status, 200);
  assert.deepEqual(await activityView.json(), privateView);
  assert.equal((await exchange("approved")).status, 401);
  assert.equal((await fetch(origin + `${roomApi}/view`, { headers: { Cookie: cookie } })).status, 401);
  assert.equal((await activityApi("/api/v1/auth/signout", { body: {}, cookie })).status, 204);
  assert.equal((await activityApi(`${roomApi}/view`, { cookie })).status, 401);
  assert.deepEqual(await view(recovery), privateView);
  await checkActivityIframe();
  console.log(
    "Discord browser and Activity sessions, seat recovery, and staging allowlist checks passed.",
  );
} finally {
  await browser?.close();
  await worker?.dispose();
  await rm(directory, { recursive: true, force: true });
}
