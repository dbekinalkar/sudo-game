import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { createHash, generateKeyPairSync, sign } from "node:crypto";
import { once } from "node:events";
import { mkdtemp, readdir, rm } from "node:fs/promises";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { convertV4MiniflareOptions, Miniflare } from "miniflare";
import type { APIRequestContext, Browser, BrowserContext } from "playwright-core";
import type { ActionMenu, LegalChoices, Lobby, MatchProjection, Rooms } from "../client/protocol.ts";
import type { RoomChange } from "../client/room-events.ts";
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
const nextInstance = "i-returned-activity";
const raceInstance = "i-four-player-activity";
const matchIds = [accountId, "406000000000000001", "406000000000000002", "406000000000000003"];
const lateId = "406000000000000004";
const chatChannel = "406000000000000100";
const scoreboardId = "406000000000000200";
type Invitation = {
  content: string;
  flags?: number;
  allowed_mentions: { parse: string[]; users?: string[] };
  attachments?: { filename: string; description: string }[];
  components: { type: number; components: { type: number; style: number; label: string; custom_id?: string; url?: string }[] }[];
};
const chatPosts: {
  method: string; scoreboard: boolean; content: string; users?: string[]; lobby?: Invitation;
  lobbyPng?: string;
}[] = [];
const avatarRequests: string[] = [];
const interactionKeys = generateKeyPairSync("ed25519");
const activityAllowlist = [...matchIds, lateId].join(",");
const instances = new Map([
  [activityInstance, [...matchIds, lateId]],
  [raceInstance, [...matchIds, lateId]],
  [nextInstance, [accountId]],
]);
const avatars = new Map([
  [accountId, avatar],
  [unknownId, avatar],
]);
const usernames = new Map([
  [accountId, "campus.host"],
  [unknownId, "network.guest"],
]);
const codes = new Map<string, { id: string; challenge?: string | null }>();
let worker!: Miniflare;
let browser!: Browser;
let origin: string;
let room: string;
let privateView: MatchProjection;
let exchanges = 0;

async function start(
  port: number,
  {
    discordOnly = false,
    allowlist = "",
    localGuestHosts = false,
    activity = false,
    roomSockets = discordOnly,
    activitySockets = false,
  }: { discordOnly?: boolean; allowlist?: string; localGuestHosts?: boolean; activity?: boolean; roomSockets?: boolean; activitySockets?: boolean } = {},
) {
  const modules = await readdir(directory);
  const wasm = modules.filter((file) => file.endsWith(".wasm"));
  const data = modules.filter((file) => file.endsWith(".ttf"));
  assert(wasm.length >= 2, "Wrangler did not create both WASM modules");
  return new Miniflare(
    convertV4MiniflareOptions({
      host: "127.0.0.1",
      port,
      compatibilityDate: "2026-12-24",
      modulesRoot: directory,
      modules: [
        { type: "ESModule", path: join(directory, "index.js") },
        ...wasm.map((file) => ({ type: "CompiledWasm" as const, path: join(directory, file) })),
        ...data.map((file) => ({ type: "Data" as const, path: join(directory, file) })),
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
          simple: { limit: activity ? 1500 : 300, period: 60 },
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
        DISCORD_INTERACTIONS_PUBLIC_KEY: interactionKeys.publicKey.export({ format: "der", type: "spki" }).subarray(-32).toString("hex"),
        STAGING_DISCORD_ONLY: String(discordOnly),
        STAGING_DISCORD_IDS: allowlist,
        LOCAL_GUEST_HOSTS: String(localGuestHosts),
        ROOM_WEBSOCKETS: String(roomSockets),
        ACTIVITY_WEBSOCKETS: String(activitySockets),
      },
      async outboundService(request) {
        const url = new URL(request.url);
        if (url.origin === "https://cdn.discordapp.com") {
          avatarRequests.push(url.pathname);
          const png = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAACAAAAAgCAIAAAD8GO2jAAAAdUlEQVR4nO3Tuw3AIAxFUcZil2yQqVOzQFqoY+MP5AmELLmEe4SQU74v6KQAAiDzvAUCtC6d3wC2bjR0QKhbjOMBta4aq19wBCAb6t09Nvkjuc7vAQD/ALtoxrpsdAFXXTB4YKDeM1YAw3XWCMANTNapAX9BBUbhQhMQhUfEAAAAAElFTkSuQmCC", "base64");
          return new Response(png, { headers: { "Content-Type": "image/png" } });
        }
        assert.equal(url.origin, "https://discord.com");
        if (url.pathname.endsWith("/callback")) {
          assert.equal(url.searchParams.get("with_response"), "true");
          assert.deepEqual(await request.json(), { type: 12 });
          if (url.pathname.endsWith("/unavailable.token/callback"))
            return new Response(null, { status: 503 });
          return Response.json({ resource: { activity_instance: { id: raceInstance } } });
        }
        if (url.pathname.startsWith(`/api/v10/channels/${chatChannel}/messages`)) {
          assert.equal(request.headers.get("Authorization"), "Bot test-bot");
          const image = request.headers.get("Content-Type")?.startsWith("multipart/form-data") ?? false;
          let data: Invitation;
          let lobby: Invitation | undefined;
          let lobbyPng: string | undefined;
          if (image) {
            const form = await request.formData();
            data = JSON.parse(String(form.get("payload_json")));
            const png = form.get("files[0]");
            assert(png instanceof File);
            assert.equal(png.name, data.attachments?.[0].filename);
            assert(["sudo-lobby.png", "sudo-scoreboard.png"].includes(png.name));
            const bytes = Buffer.from(await png.arrayBuffer());
            if (png.name === "sudo-lobby.png") {
              lobby = data;
              lobbyPng = bytes.toString("base64");
            }
            assert.equal(bytes.readUInt32BE(16), 800);
            if (request.method === "PATCH") assert(url.pathname.endsWith("/" + scoreboardId));
          } else {
            data = await request.json() as typeof data;
            assert.equal(data.allowed_mentions.users?.length, 1);
          }
          assert.deepEqual(data.allowed_mentions.parse, []);
          chatPosts.push({ method: request.method, scoreboard: image && !lobby, lobby, lobbyPng, content: data.content, users: data.allowed_mentions.users });
          return Response.json({ id: image ? scoreboardId : "406000000000000201" });
        }
        if (url.pathname === "/api/v10/oauth2/token") {
          exchanges++;
          const body = new URLSearchParams(await request.text());
          assert.equal(body.get("client_id"), clientId);
          assert.equal(body.get("client_secret"), "test-credential");
          assert.equal(body.get("grant_type"), "authorization_code");
          const code = body.get("code");
          const grant = code ? codes.get(code) : undefined;
          if (!grant || !code) return new Response(null, { status: 400 });
          codes.delete(code);
          if (grant.challenge) {
            assert.equal(body.get("redirect_uri"), origin + callback);
            const verifier = body.get("code_verifier");
            assert(verifier);
            assert.equal(
              createHash("sha256")
                .update(verifier)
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
          const instance = url.pathname.split("/").at(-1);
          if (instance === "i-busy")
            return new Response(null, { status: 429, headers: { "Retry-After": "3" } });
          if (!instance || !instances.has(instance))
            return new Response(null, { status: 404 });
          return Response.json({
            application_id: clientId,
            instance_id: instance,
            users: instances.get(instance),
          });
        }
        assert.equal(url.pathname, "/api/v10/users/@me");
        const authorization = request.headers.get("Authorization");
        assert(authorization);
        const id = authorization.replace("Bearer ", "");
        return Response.json({
          id,
          username: usernames.get(id),
          avatar: avatars.get(id) ?? null,
        });
      },
    }),
  );
}

function api(context: BrowserContext, path: string, data?: unknown, options: Parameters<APIRequestContext["fetch"]>[1] = {}) {
  return context.request.fetch(origin + path, {
    maxRedirects: 0,
    ...(data === undefined
      ? {}
      : { method: "POST", data, headers: { Origin: origin } }),
    ...options,
  });
}

function authorize(url: string, id: string) {
  const params = new URL(url).searchParams;
  assert.equal(params.get("scope"), "identify");
  assert.equal(params.get("code_challenge_method"), "S256");
  const redirectUri = params.get("redirect_uri");
  const state = params.get("state");
  assert(redirectUri && state);
  const redirect = new URL(redirectUri);
  redirect.searchParams.set("iss", "https://discord.com");
  redirect.searchParams.set("state", state);
  if (id === "cancel") {
    redirect.searchParams.set("error", "access_denied");
  } else {
    const code = `test-${crypto.randomUUID()}`;
    codes.set(code, { challenge: params.get("code_challenge"), id });
    redirect.searchParams.set("code", code);
  }
  return redirect;
}

async function begin(context: BrowserContext, mode: "link" | "signin" | "refresh", returnTo = room): Promise<string> {
  const response = await api(context, "/api/v1/auth/discord/start", {
    mode,
    returnTo,
  });
  assert.equal(response.status(), 200, await response.text());
  return (await response.json()).authorize;
}

async function finish(context: BrowserContext, authorization: string, id: string, outcome: string, returnTo = room) {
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

const activityApi = (path: string, { body, cookie, headers = {} }: { body?: unknown; cookie?: string; headers?: Record<string, string> } = {}) =>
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
const exchange = (code: string, instance = activityInstance, headers?: Record<string, string>) =>
  activityApi("/api/v1/auth/discord/activity", { body: { code, instance }, headers });

const upgrade = (path: string, requestOrigin: string, credential: string) => worker.dispatchFetch(
  origin + path + "/events",
  { headers: { Upgrade: "websocket", Origin: requestOrigin, Cookie: credential } },
);

async function subscribeActivity(path: string, cookie: string, seat: number) {
  // The simulated proxy sends no custom Activity header on upgrade.
  const response = await upgrade(path, activityOrigin, cookie);
  assert.equal(response.status, 101);
  const socket = response.webSocket;
  assert(socket);
  const changes: RoomChange[] = [];
  const ready = new Promise<{ leaseMs: number; type: string; scope: string; seat: number }>((resolve, reject) => {
    const timeout = setTimeout(() => reject(new Error("Activity socket did not send ready")), 4000);
    socket.addEventListener("message", ({ data }) => {
      const event = JSON.parse(data.toString());
      if (event.type === "ready") {
        clearTimeout(timeout);
        resolve(event);
      } else changes.push(event);
    });
  });
  socket.accept();
  const { leaseMs, ...received } = await ready;
  assert(leaseMs > 0 && leaseMs <= 600000);
  assert.deepEqual(received, { v: 1, type: "ready", scope: "match", seat });
  return { socket, changes };
}

async function checkActivityIframe() {
  const context = await browser.newContext();
  const page = await context.newPage();
  // Forward the iframe's partitioned cookie on the headerless upgrade.
  await page.routeWebSocket("**/events", async (client) => {
    const { pathname } = new URL(client.url());
    const cookie = (await context.cookies(activityOrigin)).find(({ name }) => name === "sudo_activity");
    const response = await upgrade(pathname.slice(0, -"/events".length), activityOrigin,
      cookie ? `${cookie.name}=${cookie.value}` : "");
    if (!response.webSocket) {
      await client.close({ code: 1008 });
      return;
    }
    const server = response.webSocket;
    let clientClosed = false;
    server.addEventListener("message", ({ data }) => client.send(typeof data === "string" ? data : Buffer.from(new Uint8Array(data))));
    server.addEventListener("close", ({ code, reason }) => {
      if (!clientClosed) void client.close({ code: code === 1006 ? 1012 : code, reason });
    });
    client.onClose(() => {
      clientClosed = true;
      if (server.readyState === 1) server.close();
    });
    server.accept();
  });
  let invited = false;
  let sharedImage = false;
  let sharedDialog = false;
  const mediaUrl = "https://cdn.discordapp.com/attachments/123456789012345678/234567890123456789/sudo-scoreboard.png";
  await context.exposeFunction("nextActivityCode", () => {
    const code = crypto.randomUUID();
    codes.set(code, { id: accountId });
    return code;
  });
  await context.exposeFunction("recordActivityInvite", () => { invited = true; });
  await context.exposeFunction("recordShareDialog", (url: string) => {
    assert.equal(url, mediaUrl);
    sharedDialog = true;
  });
  await context.route(`https://discord.com/api/v10/applications/${clientId}/attachment`, async (route) => {
    const headers = {
      "Access-Control-Allow-Origin": activityOrigin,
      "Access-Control-Allow-Methods": "POST, OPTIONS",
      "Access-Control-Allow-Headers": "Authorization",
    };
    if (route.request().method() === "OPTIONS")
      return route.fulfill({ status: 204, headers });
    assert.equal(route.request().method(), "POST");
    assert.equal(route.request().headers().authorization, `Bearer ${accountId}`);
    const body = route.request().postDataBuffer();
    assert(body);
    const contentType = route.request().headers()["content-type"];
    const data = await new Response(Uint8Array.from(body), {
      headers: { "Content-Type": contentType },
    }).formData();
    const image = data.get("file");
    assert(image instanceof File);
    assert.equal(image.name, "sudo-scoreboard.png");
    assert.equal(image.type, "image/png");
    const png = Buffer.from(await image.arrayBuffer());
    assert.deepEqual([...png.subarray(0, 8)], [137, 80, 78, 71, 13, 10, 26, 10]);
    assert.equal(png.readUInt32BE(16), 800);
    assert.equal(png.readUInt32BE(20), 450);
    sharedImage = true;
    return route.fulfill({ headers, json: { attachment: { url: mediaUrl } } });
  });
  await context.route(`${activityOrigin}/**`, async (route) => {
    const url = new URL(route.request().url());
    if (url.pathname.startsWith("/discord-cdn/"))
      return route.fulfill({ status: 404 });
    const headers = await route.request().allHeaders();
    // Forward the iframe browser request as Discord's proxy would.
    delete headers.host;
    const requestBody = route.request().postDataBuffer();
    const response = await fetch(origin + url.pathname + url.search, {
      method: route.request().method(),
      headers,
      body: requestBody ? Uint8Array.from(requestBody) : undefined,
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
        window.addEventListener("message", async (event) => {
          if (event.origin !== ${JSON.stringify(activityOrigin)}) return;
          const [opcode, frame] = event.data;
          let reply;
          if (opcode === 0) {
            reply = { cmd: "DISPATCH", evt: "READY", nonce: null,
              data: { v: 1, config: { api_endpoint: "", environment: "test" } } };
          } else if (frame.cmd === "AUTHORIZE" && frame.args.scope.join() === "identify") {
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: { code: await nextActivityCode() } };
          } else if (frame.cmd === "AUTHENTICATE" && frame.args.access_token === "${accountId}") {
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: {
              access_token: "${accountId}",
              user: { id: "${accountId}", username: "campus.host", discriminator: "0", public_flags: 0 },
              scopes: ["identify"], expires: "2030-01-01T00:00:00Z",
              application: { id: "${clientId}", name: "SUDO", description: "" },
            } };
          } else if (frame.cmd === "OPEN_INVITE_DIALOG") {
            await recordActivityInvite();
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: null };
          } else if (frame.cmd === "OPEN_SHARE_MOMENT_DIALOG") {
            await recordShareDialog(frame.args.mediaUrl);
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: null };
          } else if (frame.cmd === "SUBSCRIBE" && frame.evt === "ACTIVITY_LAYOUT_MODE_UPDATE") {
            document.body.dataset.layoutSubscribed = "";
            reply = { cmd: frame.cmd, nonce: frame.nonce, evt: null, data: { evt: frame.evt } };
          }
          if (reply) event.source.postMessage([1, reply], event.origin);
        });
        </script>
        <iframe style="position:fixed;inset:0;width:100%;height:100dvh;border:0" src="${activityOrigin}/?frame_id=test-frame&instance_id=${activityInstance}&platform=desktop"></iframe>`,
    }),
  );
  try {
    await page.goto("https://discord.com/sudo-activity-test");
    const frame = page.frameLocator("iframe");
    const invite = frame.getByRole("button", { name: "Invite in Discord" });
    await frame.getByRole("button", { name: "Ready", exact: true }).waitFor();
    await page.locator("body[data-layout-subscribed]").waitFor();
    const summary = frame.getByRole("region", { name: "Match summary" });
    await page.setViewportSize({ width: 400, height: 225 });
    await summary.getByText("Lobby · Turn 0").waitFor();
    await summary.getByRole("heading", { name: "SUDO" }).waitFor();
    await invite.waitFor({ state: "hidden" });
    await page.setViewportSize({ width: 1360, height: 900 });
    await invite.click({ timeout: 12000 });
    await invite.locator("xpath=self::button[not(@disabled)]").waitFor();
    assert(invited);
    await frame.getByRole("checkbox", { name: /Asynchronous play/ }).check();
    await frame.getByRole("button", { name: "Save settings" }).click();
    await frame.getByText("Asynchronous play", { exact: true }).first().waitFor();
    await frame.getByRole("button", { name: "Copy room code" }).waitFor();
    await frame.getByRole("link", { name: "My rooms" }).click();
    const roomLink = frame.locator(`a.room-row[href^="${room}?"]`);
    await roomLink.waitFor({ timeout: 12000 }).catch(async (error) => {
      throw new Error(await frame.locator("body").innerText(), { cause: error });
    });
    await roomLink.focus();
    await roomLink.press("Enter");
    await frame.getByRole("tab", { name: "Board", exact: true })
      .waitFor({ timeout: 12000 })
      .catch(async (error) => {
        throw new Error(await frame.locator("body").innerText(), { cause: error });
      });
    const share = frame.getByRole("button", { name: "Share scoreboard" });
    await share.click();
    await share.locator("xpath=self::button[not(@disabled)]").waitFor();
    assert(sharedImage && sharedDialog, "The scoreboard PNG should reach Discord’s share dialog");
    const switchLayout = (layout: number) => page.evaluate(({ layout, activityOrigin }) => {
      document.querySelector("iframe")?.contentWindow?.postMessage([1, {
        cmd: "DISPATCH",
        evt: "ACTIVITY_LAYOUT_MODE_UPDATE",
        nonce: null,
        data: { layout_mode: layout },
      }], activityOrigin);
    }, { layout, activityOrigin });
    await switchLayout(1);
    await summary.getByText(privateView.turn ? `Turn ${privateView.turn}` : "Setup · Turn 0").waitFor();
    const rows = summary.getByRole("row");
    assert.equal(await rows.count(), privateView.players.length + 1);
    assert.deepEqual(await rows.nth(1).getByRole("cell").allTextContents(), [
      privateView.players[0].faction,
      usernames.get(accountId),
      String(privateView.players[0].score),
    ]);
    await frame.locator(".map-viewport").waitFor({ state: "hidden" });
    await page.setViewportSize({ width: 400, height: 225 });
    await summary.getByRole("heading", { name: "SUDO" }).waitFor();
    await switchLayout(0);
    await summary.waitFor({ state: "hidden" });
    await frame.locator(".map-viewport").waitFor({ state: "visible" });
    for (const [width, height] of [[1448, 540], [900, 460], [390, 600], [1640, 720]]) {
      await page.setViewportSize({ width, height });
      const map = frame.locator(".map-viewport");
      const geometry = await map.evaluate(async (viewport) => {
        // The board measures the rendered controls after an iframe resize.
        await new Promise((resolve) => requestAnimationFrame(() => requestAnimationFrame(resolve)));
        const match = document.querySelector(".match-app")!.getBoundingClientRect();
        const graph = viewport.querySelector(".network-map")!.getBoundingClientRect();
        const nodes = [...viewport.querySelectorAll<HTMLElement>("[data-node]")]
          .map((node) => ({ id: node.dataset.node, box: node.getBoundingClientRect() }));
        const overlap = nodes.flatMap(({ id, box }, index) => nodes.slice(index + 1)
          .filter(({ box: other }) =>
            box.left < other.right && box.right > other.left &&
            box.top < other.bottom && box.bottom > other.top
          )
          .map((other) => [id, other.id]));
        const clipped = nodes.filter(({ box }) =>
          box.left < graph.left || box.right > graph.right ||
          box.top < graph.top || box.bottom > graph.bottom
        ).map(({ id }) => id);
        return { height: match.height, width: match.width, overlap, clipped, count: nodes.length };
      });
      assert.deepEqual(geometry, { width, height, overlap: [], clipped: [], count: 12 });
      const hand = frame.locator(".hand-peek");
      const showHand = frame.getByRole("button", { name: "Show hand", exact: true });
      if (height <= 650) {
        await hand.waitFor({ state: "hidden" });
        await showHand.click();
        await hand.waitFor({ state: "visible" });
        await frame.getByRole("button", { name: "Hide hand", exact: true }).click();
        await hand.waitFor({ state: "hidden" });
      } else {
        await hand.waitFor({ state: "visible" });
        await showHand.waitFor({ state: "hidden" });
      }
      await map.locator('[data-node="C2"]').click();
    }
    for (const width of [1360, 740]) {
      await page.setViewportSize({ width, height: 900 });
      if (width > 760)
        await frame.getByLabel("Match actions").waitFor({ state: "visible" });
      for (const label of ["Board", "Hand", "Log", "Help"]) {
        if (width <= 760)
          await frame.getByRole("button", { name: /^Match menu/ }).click();
        const tab = frame.getByRole("tab", { name: label, exact: true });
        await tab.focus({ timeout: 12000 });
        await tab.press("Enter");
        if (width <= 760)
          await frame.getByRole("button", { name: "Match menu · " + label }).waitFor();
        else assert.equal(await tab.getAttribute("aria-selected"), "true");
      }
    }
    await frame.getByRole("link", { name: "My rooms" }).click();
    await frame.getByRole("button", { name: "Open Activity room" }).click();
    await invite.waitFor();
    await frame.getByRole("button", { name: "Ready", exact: true }).waitFor();
  } finally {
    await context.close();
  }
}

async function checkActivityMatch(port: number, browserAccount: BrowserContext) {
  async function signIn(id: string, instance: string) {
    const code = crypto.randomUUID();
    codes.set(code, { id });
    const response = await exchange(code, instance);
    assert.equal(response.status, 200, await response.clone().text());
    const cookie = response.headers.get("Set-Cookie");
    assert(cookie);
    return {
      cookie: cookie.split(";")[0],
      room: (await response.json()).room,
    };
  }
  async function call<T = unknown>(session: Awaited<ReturnType<typeof signIn>>, path: string, body?: unknown, status = 200): Promise<T> {
    const response = await activityApi(path, { cookie: session.cookie, body });
    const data = await response.json();
    assert.equal(response.status, status, JSON.stringify(data));
    return data;
  }
  const command = {
    type: 2,
    application_id: clientId,
    data: { type: 1, name: "sudo" },
    member: { user: { id: accountId } },
    channel_id: chatChannel,
    id: "406000000000000101",
    token: "test.token",
  };
  const launch = await signedInteraction(command);
  assert.equal(launch.status, 202);
  const waitForChat = async (predicate: (post: typeof chatPosts[number]) => boolean) => {
    const deadline = Date.now() + 12000;
    let post = chatPosts.find(predicate);
    while (!post && Date.now() < deadline) {
      await new Promise((resolve) => setTimeout(resolve, 100));
      post = chatPosts.find(predicate);
    }
    assert(post, JSON.stringify(chatPosts.map(({ method, content, lobby }) =>
      [method, lobby?.attachments?.[0].description ?? content])));
    return post;
  };
  const { lobby: invitation } = await waitForChat(({ lobby, method }) => Boolean(lobby && method === "POST"));
  assert(invitation);
  assert.equal(invitation.attachments?.[0].description.match(/Open seat/g)?.length, 4);
  assert.equal(invitation.flags, undefined);
  assert.deepEqual(invitation.allowed_mentions, { parse: [] });
  const [joinButton, browserButton] = invitation.components[0].components;
  assert.equal(joinButton.label, "Join SUDO");
  assert.equal(joinButton.style, 1);
  assert.equal(browserButton.style, 5);
  const join = {
    type: 3,
    application_id: clientId,
    data: { component_type: 2, custom_id: joinButton.custom_id },
    member: { user: { id: matchIds[1] } },
    channel_id: chatChannel,
    id: "406000000000000102",
    token: "join.token",
  };
  assert.equal((await signedInteraction({ ...join, channel_id: scoreboardId })).status, 400);
  const blocked = await signedInteraction({ ...join, member: { user: { id: unknownId } } });
  assert.equal((await blocked.json()).data.flags, 64);
  assert.deepEqual(await (await signedInteraction(join)).json(), { type: 12 });
  const sessions = await Promise.all(matchIds.map((id) => signIn(id, raceInstance)));
  const shared = "/api/v1/activity/room";
  const launches = await Promise.all(
    sessions.map((session) => call<{ room: string }>(session, shared, { instance: raceInstance })),
  );
  const id = launches[0].room;
  assert.equal(browserButton.url, `${origin}/rooms/${id}`);
  assert.equal(joinButton.custom_id, `sudo:join:${chatChannel}:${id}`);
  assert(launches.every((result) => result.room === id));
  const endpoint = `/api/v1/rooms/${id}`;
  const lobby = (session: Awaited<ReturnType<typeof signIn>>) => call<Lobby>(session, `${endpoint}/lobby`);
  const initial = await Promise.all(sessions.map(lobby));
  const hosts = initial.flatMap((value, index) => value.host ? [index] : []);
  assert.equal(hosts.length, 1);
  assert.equal(initial[hosts[0]].seat, 1);
  const seats = [1, 2, 3, 4];
  const clients = seats.map((seat) => sessions[initial.findIndex((value) => value.seat === seat)]);
  assert(clients.every(Boolean), "Every Activity participant should have a distinct seat");
  assert(initial.every(({ seats }) => seats?.filter(({ claimed }) => claimed).length === 4));
  const callSeat = <T,>(seat: number, operation: string, body?: unknown, status?: number) =>
    call<T>(clients[seat - 1], `${endpoint}/${operation}`, body, status);
  await call(clients[0], shared, { instance: raceInstance });
  assert.deepEqual(await lobby(clients[0]), initial[hosts[0]]);
  assert.equal(initial[hosts[0]].config?.players, 4);
  await callSeat(2, "configure", initial[hosts[0]].config, 403);
  const asynchronous = await callSeat<Lobby>(1, "configure", {
    ...initial[hosts[0]].config,
    asynchronous: true,
  });
  assert.equal(asynchronous.config?.asynchronous, true);
  const lobbyDescription = (post: typeof chatPosts[number]) => post.lobby?.attachments?.[0].description ?? "";
  const populated = await waitForChat((post) =>
    post.method === "PATCH" && lobbyDescription(post).includes("Asynchronous") &&
    lobbyDescription(post).includes(usernames.get(accountId)!));
  assert.deepEqual(populated.lobby?.components, invitation.components);
  assert(!lobbyDescription(populated).includes("Open seat"));
  assert(avatarRequests.includes(`/avatars/${accountId}/${avatar}.png`));
  assert(avatarRequests.some((path) => path.startsWith("/embed/avatars/")));
  const imagePage = await browserAccount.newPage();
  try {
    const avatarPixel = await imagePage.evaluate(async (png) => {
      const image = await createImageBitmap(await (await fetch(`data:image/png;base64,${png}`)).blob());
      const canvas = new OffscreenCanvas(image.width, image.height);
      const context = canvas.getContext("2d")!;
      context.drawImage(image, 0, 0);
      return Array.from(context.getImageData(62, 208, 1, 1).data);
    }, populated.lobbyPng);
    assert.deepEqual(avatarPixel, [224, 247, 234, 255], "The uploaded PNG should contain the Discord avatar");
  } finally {
    await imagePage.close();
  }
  const late = await signIn(lateId, raceInstance);
  instances.set(raceInstance, matchIds);
  await call(late, shared, { instance: raceInstance }, 403);
  await call(late, `${endpoint}/join`, { seat: 2 }, 403);
  instances.set(raceInstance, [...matchIds, lateId]);
  assert.deepEqual(await call(late, shared, { instance: raceInstance }, 409), {
    error: "The Activity lobby is full.",
  });
  assert.equal((await lobby(late)).seat, 0);
  await call(late, `${endpoint}/join`, { seat: 4 }, 409);

  const busy = await activityApi(shared, {
    cookie: clients[0].cookie,
    body: { instance: "i-busy" },
  });
  assert.equal(busy.status, 429);
  assert.equal(busy.headers.get("Retry-After"), "3");
  const isolated = await signIn(accountId, nextInstance);
  assert.equal(isolated.room, null);
  assert.notEqual((await call<{ room: string }>(isolated, shared, { instance: nextInstance })).room, id);
  await Promise.all(seats.map((seat) => callSeat(seat, "ready", { ready: true })));
  await waitForChat((post) => post.method === "PATCH" && (lobbyDescription(post).match(/, ready/g)?.length === 4));
  await callSeat(1, "start", {});
  await waitForChat(({ scoreboard, method, content }) => scoreboard && method === "PATCH" && content.includes("Turn 0"));
  await waitForChat(({ users }) => Boolean(users?.length));
  await call(late, shared, { instance: raceInstance }, 409);
  await call(late, `${endpoint}/join`, { seat: 4 }, 409);
  await call(late, `${endpoint}/view`, undefined, 403);
  const views = await Promise.all(seats.map((seat) => callSeat<MatchProjection>(seat, "view")));
  assert.deepEqual(views.map(({ seat }) => seat), seats);
  assert.equal(new Set(views.flatMap(({ hand }) => hand.map(({ id }) => id))).size, 12);
  const opened = views[0] as MatchProjection & { placementSeat?: number };
  const firstResponder = opened.response?.responder ?? opened.placementSeat ?? opened.active;
  assert.deepEqual(chatPosts.find(({ users }) => users)?.users, [
    matchIds[sessions.indexOf(clients[firstResponder - 1])],
  ]);
  const sockets = await Promise.all(clients.map((client, index) =>
    subscribeActivity(endpoint, client.cookie, index + 1),
  ));
  const browserView = await api(browserAccount, `${endpoint}/view`);
  const accountSeat = initial[0].seat;
  assert.deepEqual(await browserView.json(), views[accountSeat - 1]);
  assert.equal(views[accountSeat - 1].seenRevision, null);
  await callSeat(accountSeat, "seen", { revision: 0 });
  const resumed = await call(isolated, `${endpoint}/view`);
  assert.deepEqual(resumed, { ...views[accountSeat - 1], seenRevision: 0 });
  assert((await call<Rooms>(isolated, "/api/v1/rooms")).rooms.some((entry) => entry.id === id));

  const priority = [
    "pass", "end", "discard", "licenses", "submit", "job", "operator",
    "setup-microsoft", "setup-ibm", "setup-gnu", "setup-virus",
  ];
  let actions = 0;
  const revisions: number[] = [];
  let ending;
  for (;;) {
    const table = await callSeat<MatchProjection & { placementSeat?: number }>(1, "view");
    if (table.winner || table.turn >= 20) {
      ending = table.winner ? `a win by seat ${table.winner}` : `turn ${table.turn}`;
      break;
    }
    assert(actions < 250, "Match did not progress to turn 20");
    const seat = table.placementSeat ?? table.response?.responder ?? table.active;
    const revision = table.revision;
    const available = await callSeat<ActionMenu>(seat, "choices", { revision });
    // The live room uses a random deal. Battles can require a loss assignment
    // or another mandatory response outside the normal turn shortcuts.
    const command =
      priority.find((item) => available.actions.includes(item)) ??
      available.actions[0];
    assert(command, available.actions.join(" "));
    const args: string[] = [];
    for (;;) {
      const choice = await callSeat<LegalChoices>(seat, "choices", { revision, command, prefix: args });
      if (choice.complete) break;
      assert(choice.options.length, command);
      args.push(choice.options[0].value);
    }
    const submission = {
      id: `activity-${actions++}`, revision, command, args,
    };
    const receipt = await callSeat<{ revision: number }>(seat, "action", submission);
    if (receipt.revision > revision + 1)
      assert.deepEqual(await callSeat(seat, "action", submission), receipt);
    revisions.push(receipt.revision);
  }
  assert(actions > 0);
  await waitForChat(({ scoreboard, method, content }) =>
    scoreboard && method === "PATCH" && /Turn [1-9]/.test(content));
  assert.equal(chatPosts.filter(({ lobby, scoreboard, method }) => (lobby || scoreboard) && method === "POST").length, 1);
  const lastRevision = revisions.at(-1)!;
  const historical = await call<MatchProjection[]>(isolated,
    `${endpoint}/history?after=0&before=${lastRevision}`);
  assert.equal(historical[0]?.revision, 0, "Keep the acknowledged baseline after recent snapshots expire");
  assert(historical.length > 1 && historical.length <= 8);
  assert(historical.every((entry) => entry.seat === accountSeat && entry.revision < lastRevision));
  assert(historical.every((entry, index) => index === 0 || entry.revision > historical[index - 1].revision));
  await callSeat(accountSeat, "seen", { revision: lastRevision });
  await callSeat(accountSeat, "seen", { revision: lastRevision - 1 });
  assert.equal((await call<MatchProjection>(isolated, `${endpoint}/view`)).seenRevision, lastRevision);
  const otherSeat = accountSeat === 1 ? 2 : 1;
  assert.equal((await callSeat<MatchProjection>(otherSeat, "view")).seenRevision, null);
  const before = await call(isolated, `${endpoint}/view`);
  const noticeDeadline = Date.now() + 4000;
  while (sockets.some(({ changes }) => changes.length < actions) && Date.now() < noticeDeadline)
    await new Promise((resolve) => setTimeout(resolve, 25));
  for (const { socket, changes } of sockets) {
    assert.deepEqual(changes, revisions.map((revision) => ({
      v: 1, type: "changed", scope: "match", revision,
    })));
    socket.close();
  }
  await worker.dispose();
  worker = await start(port, { discordOnly: true, allowlist: activityAllowlist, activity: true });
  await worker.ready;
  assert.deepEqual(await call(isolated, `${endpoint}/view`), before);
  assert.equal((await upgrade(endpoint, activityOrigin, isolated.cookie)).status, 404);
  assert.equal((await signIn(accountId, raceInstance)).room, id);
  assert.equal((await call<{ room: string }>(isolated, shared, { instance: raceInstance })).room, id);
  console.log(`Four Activity players reached ${ending} after ${actions} actions. Room and seat survived restart.`);
}

function signedInteraction(payload: unknown, { age = 0, changeBody = false } = {}) {
    const timestamp = String(Math.floor(Date.now() / 1000) - age);
    const body = JSON.stringify(payload);
    const signature = sign(null, Buffer.from(timestamp + body), interactionKeys.privateKey).toString("hex");
    return fetch(origin + "/api/v1/discord/interactions", {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        "X-Signature-Timestamp": timestamp,
        "X-Signature-Ed25519": signature,
      },
      body: changeBody ? body + " " : body,
    });
}

async function checkChatLaunch() {
  const endpoint = origin + "/api/v1/discord/interactions";
  const post = signedInteraction;
  const launch = { type: 2, application_id: clientId, data: { type: 1, name: "sudo" } };
  assert.equal((await fetch(endpoint)).status, 405);
  assert.equal((await fetch(endpoint, { method: "POST", body: '{"type":1}' })).status, 401);
  assert.equal((await post({ type: 1 }, { changeBody: true })).status, 401);
  assert.equal((await post({ type: 1 }, { age: 360 })).status, 401);
  assert.deepEqual(await (await post({ type: 1 })).json(), { type: 1 });
  assert.equal((await post({ ...launch, application_id: unknownId, user: { id: accountId } })).status, 400);
  assert.equal((await post({ ...launch, data: { type: 1, name: "other" }, user: { id: accountId } })).status, 400);
  assert.deepEqual(await (await post({ ...launch, user: { id: accountId } })).json(), { type: 12 });
  assert.deepEqual(await (await post({ ...launch, member: { user: { id: accountId } } })).json(), { type: 12 });
  const fallback = await post({
    ...launch, user: { id: accountId }, channel_id: chatChannel,
    id: "406000000000000103", token: "unavailable.token",
  });
  const fallbackInvite = await fallback.json();
  assert.equal(fallbackInvite.type, 4);
  assert.equal(fallbackInvite.data.flags, undefined);
  assert.equal(fallbackInvite.data.components[0].components[0].custom_id, `sudo:join:${chatChannel}`);
  assert.deepEqual(await (await post({ ...launch, user: { id: unknownId } })).json(), {
    type: 4,
    data: { content: "This Discord account is not on the staging allowlist.", flags: 64 },
  });
}

try {
  execFileSync(
    join(web, "node_modules/.bin/wrangler"),
    ["deploy", "--env", "staging", "--dry-run", "--outdir", directory],
    { cwd: web, stdio: "pipe" },
  );
  const server = createServer().listen(0, "127.0.0.1");
  await once(server, "listening");
  const address = server.address();
  assert(address && typeof address !== "string");
  const { port } = address;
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
    .evaluate((logo) => (logo as HTMLImageElement).decode());
  await page
    .getByRole("img", { name: /Four-player SUDO match on Campus/ })
    .evaluate((preview) => (preview as HTMLImageElement).decode());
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
  const view = async (context: BrowserContext): Promise<MatchProjection> => {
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
      ?.httpOnly,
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
  const tracked: Rooms = await (await api(recovery, "/api/v1/rooms")).json();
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
  worker = await start(port, { roomSockets: true });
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
  const profileLobby = (await api(recovery, "/api/v1/rooms", {})).headers().location;
  const profileViewer = await unrelated.newPage();
  await profileViewer.goto(origin + profileLobby);
  await profileViewer.getByText(/campus\.admin/).waitFor();
  const profileLobbyApi = "/api/v1" + profileLobby + "/lobby";
  const beforeRefresh = await (await api(unrelated, profileLobbyApi)).json();
  usernames.set(accountId, "campus.ops");
  await finish(recovery, await begin(recovery, "refresh", profileLobby), accountId, "profile-updated", profileLobby);
  const afterRefresh = await (await api(unrelated, profileLobbyApi)).json();
  assert.equal(afterRefresh.revision, beforeRefresh.revision);
  await profileViewer.evaluate(() => document.dispatchEvent(new Event("visibilitychange")));
  await profileViewer.getByText(/campus\.ops/).waitFor();
  await profileViewer.close();
  usernames.set(accountId, "campus.admin");
  const otherTab = await recovery.newPage();
  const subscriptionOpened = otherTab.waitForEvent("websocket", {
    predicate: (socket) => socket.url().endsWith("/events"),
  });
  await otherTab.goto(origin + room);
  await otherTab.locator(".match-shell").waitFor();
  const subscriptionClosed = (await subscriptionOpened).waitForEvent("close");
  const signedInDesk = await recovery.newPage();
  await signedInDesk.goto(origin);
  await signedInDesk.locator(".site-tools .account-menu summary").click();
  const signedOut = signedInDesk.waitForResponse((response) => response.url().endsWith("/signout"));
  await signedInDesk.getByRole("button", { name: "Sign out", exact: true }).click();
  assert.equal((await signedOut).status(), 204);
  await subscriptionClosed;
  await otherTab.locator(".match-shell").waitFor({ state: "detached" });
  await otherTab.close();
  await signedInDesk.close();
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
  worker = await start(port, { discordOnly: true, allowlist: activityAllowlist, activity: true });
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
  codes.set("approved", { id: accountId });
  codes.set("blocked", { id: unknownId });
  codes.set("wrong-instance", { id: accountId });
  assert.equal((await activityApi("/api/v1/activity/room", {
    body: { instance: activityInstance },
  })).status, 401);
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
  assert.deepEqual(await activityLogin.json(), { accessToken: accountId, room: null });
  const sessionCookie = activityLogin.headers.get("Set-Cookie");
  assert(sessionCookie);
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
  assert.equal((await upgrade(roomApi, activityOrigin, cookie)).status, 404);
  assert.equal((await upgrade(roomApi, origin, cookie)).status, 401);
  await worker.dispose();
  worker = await start(port, { discordOnly: true, allowlist: activityAllowlist, activity: true, activitySockets: true });
  await worker.ready;
  await checkChatLaunch();
  assert.equal((await upgrade(roomApi, activityOrigin, "")).status, 401);
  const { socket } = await subscribeActivity(roomApi, cookie, 1);
  socket.close();
  assert.equal((await exchange("approved")).status, 401);
  assert.equal((await fetch(origin + `${roomApi}/view`, { headers: { Cookie: cookie } })).status, 401);
  assert.equal((await activityApi("/api/v1/auth/signout", { body: {}, cookie })).status, 204);
  assert.equal((await activityApi(`${roomApi}/view`, { cookie })).status, 401);
  assert.equal((await upgrade(roomApi, activityOrigin, cookie)).status, 401);
  assert.deepEqual(await view(recovery), privateView);
  await checkActivityIframe();
  assert.equal(chatPosts.length, 0, "An App Launcher game must stay out of chat");
  await checkActivityMatch(port, recovery);
  console.log(
    "Discord browser and Activity sessions, seat recovery, and staging allowlist checks passed.",
  );
} finally {
  await browser?.close();
  await worker?.dispose();
  await rm(directory, { recursive: true, force: true });
}
