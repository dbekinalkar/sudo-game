import { readPreview } from "../site/preview.mjs";
import { loadEngine } from "./engine.mjs";
import { activityConfiguration } from "./discord.mjs";
import {
  accountRequest,
  authRoute,
  canCreateRoom,
  failure,
  isDiscordCallback,
  issueGuest,
  randomId,
  resolvePlayer,
  stagingAllows,
} from "./auth.mjs";

export { Accounts } from "./accounts.mjs";
export { Room } from "./room.mjs";

let preview;
const operations = {
  lobby: "GET",
  view: "GET",
  join: "POST",
  ready: "POST",
  configure: "POST",
  start: "POST",
  action: "POST",
  choices: "POST",
};

const localHosts = ["localhost", "127.0.0.1", "[::1]"];
const previewAssets = new Set([
  "/preview",
  "/preview.html",
  "/preview.mjs",
  "/browser.mjs",
]);

function roomRequest(env, id, operation, session, body) {
  return env.ROOMS.getByName(id).fetch("https://room.internal/request", {
    method: "POST",
    body: JSON.stringify({ operation, session, body }),
  });
}

async function playerRooms(env, player, after) {
  const ids = player
    ? await env.ACCOUNTS.getByName("accounts").rooms(player, after)
    : [];
  const rooms = await Promise.all(
    ids.slice(0, 12).map(async (id) => {
      const result = await roomRequest(env, id, "summary", player);
      if (result.status === 404) return null;
      if (!result.ok) throw new Error("Could not load room");
      const { seat, host, config, seats, started, expiresAt } =
        await result.json();
      if (!seat) return null;
      return {
        id,
        seat,
        host,
        map: config.map,
        deck: config.deck,
        capacity: config.players,
        claimed: seats.filter((entry) => entry.claimed).length,
        started,
        expiresAt,
      };
    }),
  );
  return Response.json(
    { rooms: rooms.filter(Boolean), next: ids.length > 12 ? ids[11] : null },
    {
      headers: { "Cache-Control": "no-store" },
    },
  );
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const local = localHosts.includes(url.hostname);
    if (previewAssets.has(url.pathname))
      return local
        ? env.ASSETS.fetch(request)
        : new Response("Not found", { status: 404 });
    if (url.pathname === "/api/preview") {
      if (!local) return failure("Unknown API route", 404);
      if (request.method !== "GET")
        return failure("Use GET", 405, { Allow: "GET" });
      preview ??= loadEngine();
      return Response.json(readPreview(await preview));
    }

    const collection = url.pathname === "/api/v1/rooms";
    const list = collection && request.method === "GET";
    const create = collection && !list;
    const route = url.pathname.match(
      /^\/api\/v1\/rooms\/([a-f0-9]{32})\/([a-z]+)$/,
    );
    const operation = create ? "create" : route?.[2];
    const auth = authRoute(url.pathname);
    const roomMethod = list
      ? "GET"
      : create
        ? "POST"
        : Object.hasOwn(operations, operation)
          ? operations[operation]
          : null;
    const method = auth ?? roomMethod;
    if (!method) return failure("Unknown API route", 404);
    if (request.method !== method)
      return failure(`Use ${method}`, 405, { Allow: method });

    const activityRequest = request.headers.get("X-Sudo-Activity") === "1";
    const activity = activityRequest ? activityConfiguration(env) : null;
    if (activityRequest && !activity)
      return failure("The Discord Activity is unavailable.", 404);
    if (!isDiscordCallback(url.pathname) || activity) {
      const origin = request.headers.get("Origin");
      if ((method === "POST" || origin) && origin !== (activity?.origin ?? url.origin))
        return failure("Origin mismatch.", 403);
      if (request.headers.get("Sec-Fetch-Site") === "cross-site")
        return failure("Cross-site API requests are blocked.", 403);
    }

    const client = request.headers.get("CF-Connecting-IP") ?? "local";
    const limiter = create ? env.ROOM_CREATION_LIMIT : env.GUEST_REQUEST_LIMIT;
    if (!(await limiter.limit({ key: client })).success)
      return failure("Too many guest requests. Try again in a minute.", 429, {
        "Retry-After": "60",
      });

    const identity = auth ? null : await resolvePlayer(request, env, activity);
    if (activity && !auth && !identity.subject)
      return failure("Sign in through Discord to use the Activity.", 401);
    if (env.STAGING_DISCORD_ONLY === "true" && !auth) {
      if (!identity.subject)
        return failure("Sign in with Discord to use staging.", 401);
      const discordId = await env.ACCOUNTS.getByName("accounts").linked(
        "discord",
        identity.subject,
      );
      if (!stagingAllows(env, discordId))
        return failure(
          "This Discord account is not on the staging allowlist.",
          403,
        );
    }
    if (create && !canCreateRoom(env, url, identity.subject))
      return failure(
        "Sign in with Discord to create a room. Guests can join by invite.",
        401,
      );

    let body = {};
    if (method === "POST") {
      if (!request.headers.get("Content-Type")?.startsWith("application/json"))
        return failure("Use application/json.", 415);
      const reader = request.body?.getReader();
      if (!reader) return failure("Invalid request.", 400);
      let bytes = 0;
      const decoder = new TextDecoder();
      let text = "";
      try {
        while (true) {
          const chunk = await reader.read();
          if (chunk.done) break;
          bytes += chunk.value.byteLength;
          if (bytes > 8192) {
            await reader.cancel();
            return failure("Request too large.", 413);
          }
          text += decoder.decode(chunk.value, { stream: true });
        }
        body = JSON.parse(text + decoder.decode());
      } catch {
        return failure("Invalid JSON.", 400);
      }
      if (!body || typeof body !== "object" || Array.isArray(body))
        return failure("Invalid request.", 400);
    }

    if (auth) return accountRequest(request, env, url, body, activity);

    const { player } = identity;
    if (list) {
      const after = url.searchParams.get("after") ?? "";
      if (after && !/^[a-f0-9]{32}$/.test(after))
        return failure("Invalid room cursor.", 400);
      return playerRooms(env, player, after);
    }
    const issueSession = !player && (create || operation === "join");
    const session = issueSession ? randomId() : player;
    const room = create ? randomId() : route[1];
    const result = await roomRequest(env, room, operation, session, body);
    if (
      session &&
      result.ok &&
      (create ||
        operation === "join" ||
        (operation === "lobby" && url.searchParams.has("remember")))
    ) {
      const { seat, expiresAt } = await result.clone().json();
      if (seat)
        await env.ACCOUNTS.getByName("accounts")
          .rememberRoom(session, room, expiresAt)
          .catch(() => {
            console.warn("Could not index the player's room.");
          });
    }
    if (!result.ok || (!create && !issueSession)) return result;
    const headers = new Headers(result.headers);
    if (issueSession) headers.set("Set-Cookie", issueGuest(url, session));
    if (create) headers.set("Location", `/rooms/${room}`);
    return new Response(result.body, { status: result.status, headers });
  },
};
