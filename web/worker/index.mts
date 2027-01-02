import { readPreview } from "../site/preview.mts";
import { loadEngine } from "./engine.mts";
import { discordInteraction } from "./interactions.mts";
import {
  activityConfiguration,
  discordProvider,
  validActivityInstance,
} from "./discord.mts";
import { roomLifetimeMs } from "./room.mts";
import type { Room, RoomRequest } from "./room.mts";
import type { WorkerEnv } from "./env.mts";
import {
  accountRequest,
  authRoute,
  canCreateRoom,
  failure,
  isDiscordCallback,
  issueGuest,
  randomId,
  requireActivityMembership,
  resolvePlayer,
  stagingAllows,
} from "./auth.mts";

export { Accounts } from "./accounts.mts";
export { Room } from "./room.mts";

type Lobby = Awaited<ReturnType<Room["lobby"]>>;
let preview: ReturnType<typeof loadEngine> | undefined;
const operations = {
  lobby: "GET",
  view: "GET",
  history: "GET",
  seen: "POST",
  events: "GET",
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

function roomRequest(
  env: WorkerEnv,
  id: string,
  operation: RoomRequest["operation"],
  session: RoomRequest["session"],
  body?: RoomRequest["body"],
) {
  return env.ROOMS.getByName(id).fetch("https://room.internal/request", {
    method: "POST",
    body: JSON.stringify({ operation, session, body }),
  });
}

async function rememberRoom(env: WorkerEnv, subject: string, room: string, result: Response) {
  const { seat, expiresAt } = await result.clone().json<Lobby>();
  if (seat)
    await env.ACCOUNTS.getByName("accounts")
      .rememberRoom(subject, room, expiresAt)
      .catch(() => console.warn("Could not index the player's room."));
}

async function playerRooms(env: WorkerEnv, player: string | null, after: string) {
  const ids = player
    ? await env.ACCOUNTS.getByName("accounts").rooms(player, after)
    : [];
  const rooms = await Promise.all(
    ids.slice(0, 12).map(async (id) => {
      const result = await roomRequest(env, id, "summary", player);
      if (result.status === 404) return null;
      if (!result.ok) throw new Error("Could not load room");
      const { seat, host, config, seats, started, expiresAt } = await result.json<Lobby>();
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
  async fetch(request: Request, env: WorkerEnv, ctx: ExecutionContext) {
    const url = new URL(request.url);
    if (url.pathname === "/api/v1/discord/interactions")
      return discordInteraction(request, env, ctx);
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
    const sharedRoom = url.pathname === "/api/v1/activity/room";
    const list = collection && request.method === "GET";
    const create = collection && !list;
    const route = url.pathname.match(
      /^\/api\/v1\/rooms\/([a-f0-9]{32})\/([a-z]+)$/,
    );
    const operation = create ? "create" : route?.[2];
    const auth = authRoute(url.pathname);
    const roomMethod = list
      ? "GET"
      : create || sharedRoom
        ? "POST"
        : operation && Object.hasOwn(operations, operation)
          ? operations[operation as keyof typeof operations]
          : null;
    const method = auth ?? roomMethod;
    if (!method) return failure("Unknown API route", 404);
    if (request.method !== method)
      return failure(`Use ${method}`, 405, { Allow: method });

    const subscription = operation === "events";
    const origin = request.headers.get("Origin");
    const activityConfig = activityConfiguration(env);
    const activityRequest = subscription
      ? Boolean(activityConfig && origin === activityConfig.origin)
      : request.headers.get("X-Sudo-Activity") === "1";
    const activity = activityRequest ? activityConfig : null;
    if ((activityRequest || sharedRoom) && !activity)
      return failure("The Discord Activity is unavailable.", 404);
    if (!isDiscordCallback(url.pathname) || activity) {
      if ((subscription || method === "POST" || origin) && origin !== (activity?.origin ?? url.origin))
        return failure("Origin mismatch.", 403);
      if (request.headers.get("Sec-Fetch-Site") === "cross-site")
        return failure("Cross-site API requests are blocked.", 403);
    }

    const roomEvents = activity
      ? env.ACTIVITY_WEBSOCKETS !== "false"
      : env.ROOM_WEBSOCKETS !== "false";
    if (subscription) {
      if (!roomEvents) return failure("Room subscriptions are disabled.", 404);
      if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket")
        return failure("Use a WebSocket upgrade.", 426, { Upgrade: "websocket" });
    }

    const client = request.headers.get("CF-Connecting-IP") ?? "local";
    const limiter = create ? env.ROOM_CREATION_LIMIT : env.GUEST_REQUEST_LIMIT;
    if (!(await limiter.limit({ key: client })).success)
      return failure("Too many guest requests. Try again in a minute.", 429, {
        "Retry-After": "60",
      });

    const identity = auth ? null : await resolvePlayer(request, env, activity);
    if (activity && !auth && !identity?.subject)
      return failure("Sign in through Discord to use the Activity.", 401);
    const staging = env.STAGING_DISCORD_ONLY === "true";
    let discordId: string | null | undefined;
    if (!auth && (staging || sharedRoom || (activity && operation === "join"))) {
      if (!identity?.subject)
        return failure("Sign in with Discord to use staging.", 401);
      discordId = await env.ACCOUNTS.getByName("accounts").linked(
        discordProvider,
        identity.subject,
      );
      if (!stagingAllows(env, discordId))
        return failure(
          "This Discord account is not on the staging allowlist.",
          403,
        );
    }
    if (create && !canCreateRoom(env, url, identity?.subject))
      return failure(
        "Sign in with Discord to create a room. Guests can join by invite.",
        401,
      );

    let body: Record<string, unknown> = {};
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
    if (!identity) return failure("Unknown API route", 404);

    const { player } = identity;
    if (subscription && route) {
      const headers = new Headers({ Upgrade: "websocket" });
      if (activity) headers.set("X-Room-Surface", "activity");
      if (player) headers.set("X-Room-Player", player);
      if (identity.expires) headers.set("X-Room-Session-Expiry", String(identity.expires));
      return env.ROOMS.getByName(route[1]).fetch("https://room.internal/events", { headers });
    }
    if (sharedRoom && activity && player) {
      if (!validActivityInstance(body.instance))
        return failure("Invalid Discord Activity instance.", 400);
      const limit = await env.ROOM_CREATION_LIMIT.limit({
        key: `activity:${player}`,
      });
      if (!limit.success)
        return failure(
          "Too many Activity room requests. Try again in a minute.",
          429,
          { "Retry-After": "60" },
        );
      const denied = await requireActivityMembership(
        activity,
        body.instance,
        discordId,
      );
      if (denied) return denied;
      const { room, expires } = await env.ACCOUNTS.getByName("accounts")
        .bindActivityRoom(
          activity.clientId,
          body.instance,
          randomId(),
          roomLifetimeMs(env),
        );
      const result = await roomRequest(env, room, "activity-open", player, {
        expiresAt: expires,
      });
      if (!result.ok) return result;
      await rememberRoom(env, player, room, result);
      return Response.json(
        { room },
        { headers: { "Cache-Control": "no-store" } },
      );
    }
    if (list) {
      const after = url.searchParams.get("after") ?? "";
      if (after && !/^[a-f0-9]{32}$/.test(after))
        return failure("Invalid room cursor.", 400);
      return playerRooms(env, player, after);
    }
    const issueSession = !player && (create || operation === "join");
    const session = issueSession ? randomId() : player;
    const room = create ? randomId() : route?.[1];
    if (!room || !operation) return failure("Unknown API route", 404);
    if (activity && operation === "join") {
      const instance = await env.ACCOUNTS.getByName("accounts")
        .activityInstance(activity.clientId, room);
      if (instance) {
        const denied = await requireActivityMembership(activity, instance, discordId);
        if (denied) return denied;
      }
    }
    if (operation === "history") {
      body = {
        after: url.searchParams.get("after"),
        before: url.searchParams.get("before"),
      };
    }
    const result = await roomRequest(env, room, operation, session, body);
    if (
      session &&
      result.ok &&
      (create ||
        operation === "join" ||
        (operation === "lobby" && url.searchParams.has("remember")))
    )
      await rememberRoom(env, session, room, result);
    const advertiseEvents = roomEvents && (operation === "lobby" || operation === "view");
    if (!result.ok || (!create && !issueSession && !advertiseEvents)) return result;
    const headers = new Headers(result.headers);
    if (advertiseEvents) headers.set("X-Sudo-Room-Events", "1");
    if (issueSession && session) headers.set("Set-Cookie", issueGuest(url, session));
    if (create) headers.set("Location", `/rooms/${room}`);
    return new Response(result.body, { status: result.status, headers });
  },
};
