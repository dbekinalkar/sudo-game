import { DurableObject } from "cloudflare:workers";
import { engineCall } from "../engine/bridge.mts";
import type { MatchEngine } from "../engine/bridge.mts";
import type { WorkerEnv } from "./env.mts";
import { actionMenu, actionText, legalChoices } from "../engine/choices.mts";
import { passEmptyInterrupts } from "../engine/battle-pace.mts";
import type { ChoiceView } from "../engine/choice-view.mts";
import type { MatchProjection } from "../client/protocol.ts";
import type { ChatLobby, ChatScoreboard } from "../site/chat-scoreboard.mts";
import { chatAvatar, putChatCard, retryDelay, sendTurnMention, snowflake } from "./chat.mts";
import { loadEngine } from "./engine.mts";
import { factions, rosterError, wormPacks } from "../site/setup.mts";

const defaultRoster = ["microsoft", "ibm", "gnu", "virus", "worm"];
const maps = [
  "campus",
  "backbone",
  "switchboard",
  "firewall",
  "partition",
  "outage",
];
const decks = ["base", "extensions", "automation"];
const roomLifetime = 7 * 24 * 60 * 60 * 1000;
const eventLease = 10 * 60 * 1000;
const lobbyConnections = 12;
const seatConnections = 2;
export function roomLifetimeMs(env: WorkerEnv) {
  const ttl = Number(env.ROOM_TTL_SECONDS);
  return Number.isSafeInteger(ttl) && ttl > 0
    ? Math.min(ttl * 1000, roomLifetime)
    : roomLifetime;
}
type RoomConfiguration = {
  players: number;
  map: string;
  deck: string;
  setup: string;
  factions: string[];
  landmarks: number;
  overlays?: number;
  wormPack?: string;
  relocateLandmark?: boolean;
  asynchronous?: boolean;
};

type Member = { session: string; ready: boolean };
type Receipt = { id: string; action: string; expected: number; revision: number };
type Subscription = { seat: number; expires: number; activity: boolean };
type Chat = {
  room: string;
  channel: string;
  url: string;
  expires: number;
  due?: number;
  message?: string;
  replaced?: string;
  scoreboard?: string;
  notified?: string;
};

type StoredRoom = {
  config: RoomConfiguration;
  members: (Member | null)[];
  expires: number;
  revision: number;
  record: string | null;
  receipts: Partial<Record<number, Receipt>>;
};

export type RoomRequest = {
  operation: string;
  session: string | null;
  body: Record<string, unknown>;
};

const defaultConfig: RoomConfiguration = {
  players: 2,
  map: "campus",
  deck: "base",
  setup: "standard",
  factions: defaultRoster.slice(0, 2),
  landmarks: 0,
  overlays: 0,
  wormPack: "base",
};
const activityConfig = { ...defaultConfig, players: 4, factions: defaultRoster.slice(0, 4) };

function response(value: unknown, status = 200) {
  return Response.json(value, {
    status,
    headers: { "Cache-Control": "no-store" },
  });
}

function failure(error: string, status = 400) {
  return response({ error }, status);
}

function closeSubscription(socket: WebSocket, code: number, reason: string) {
  try {
    socket.close(code, reason);
  } catch {
    // The connection may already be gone.
  }
}

function validArgument(command: string, value: unknown): value is string {
  return (
    typeof value === "string" &&
    (/^[a-z0-9-]{1,40}$/i.test(value) ||
      (command === "att" && /^[1-4]:(?:compute|storage|network)$/.test(value)))
  );
}

function validConfiguration(config: Record<string, unknown>): config is RoomConfiguration {
  if (!config || typeof config !== "object") return false;
  const {
    players,
    map,
    deck,
    setup,
    factions,
    landmarks,
    overlays = 0,
    wormPack = "base",
    relocateLandmark = false,
    asynchronous = false,
  } = config;
  return (
    typeof players === "number" && [2, 3, 4].includes(players) &&
    typeof map === "string" && maps.includes(map) &&
    typeof deck === "string" && decks.includes(deck) &&
    typeof setup === "string" && ["standard", "advanced", "draft"].includes(setup) &&
    typeof landmarks === "number" && [0, 1, 2].includes(landmarks) &&
    (setup !== "standard" || landmarks === 0) &&
    typeof relocateLandmark === "boolean" &&
    typeof asynchronous === "boolean" &&
    (!relocateLandmark ||
      (landmarks > 0 && ["firewall", "switchboard"].includes(map))) &&
    typeof overlays === "number" && Number.isInteger(overlays) &&
    overlays >= 0 &&
    overlays <= 7 &&
    wormPacks.some(([id]) => wormPack === id) &&
    !rosterError({ players, setup, factions, wormPack })
  );
}

function createMatch(engine: MatchEngine, seed: number, config: RoomConfiguration): { error?: string } {
  const {
    map,
    deck,
    players,
    setup,
    factions,
    landmarks,
    overlays = 0,
    wormPack = "base",
    relocateLandmark = false,
  } = config;
  return JSON.parse(
    engineCall(
      engine,
      "create",
      seed,
      map,
      deck,
      players,
      setup,
      factions.join(" "),
      landmarks,
      overlays,
      wormPack,
      Number(relocateLandmark),
    ),
  );
}

export class Room extends DurableObject<WorkerEnv> {
  private readonly lifetime: number;
  private readonly sql: SqlStorage;
  private readonly accounts: DurableObjectStub<import("./accounts.mts").Accounts>;
  private engine: MatchEngine | null;
  private loaded: string | null;

  constructor(ctx: DurableObjectState, env: WorkerEnv) {
    super(ctx, env);
    this.lifetime = roomLifetimeMs(env);
    this.sql = ctx.storage.sql;
    this.accounts = env.ACCOUNTS.getByName("accounts");
    this.sql.exec(
      "CREATE TABLE IF NOT EXISTS room (id INTEGER PRIMARY KEY, data TEXT NOT NULL)",
    );
    this.sql.exec("CREATE TABLE IF NOT EXISTS history (revision INTEGER PRIMARY KEY, record TEXT NOT NULL)");
    this.sql.exec("CREATE TABLE IF NOT EXISTS seen (seat INTEGER PRIMARY KEY, revision INTEGER NOT NULL, record TEXT)");
    this.sql.exec("CREATE TABLE IF NOT EXISTS chat (id INTEGER PRIMARY KEY, data TEXT NOT NULL)");
    this.engine = null;
    this.loaded = null;
  }

  async fetch(request: Request) {
    if (new URL(request.url).pathname === "/events" &&
        request.headers.get("Upgrade")?.toLowerCase() === "websocket")
      return this.subscribe(request);
    const event = await request.json<RoomRequest>();
    return this.ctx.blockConcurrencyWhile(() => this.dispatch(event));
  }

  subscribe(request: Request) {
    const room = this.read();
    const now = Date.now();
    if (!room || now >= room.expires)
      return failure("This invite is missing or expired.", 404);
    const player = request.headers.get("X-Room-Player");
    const seat = player ? room.members.findIndex((member) => member?.session === player) + 1 : 0;
    if (!seat && room.record)
      return failure("Claim a seat to access the match.", 403);
    const expires = Math.min(
      room.expires,
      now + eventLease,
      Number(request.headers.get("X-Room-Session-Expiry")) || Infinity,
    );
    if (expires <= now) return failure("Sign in again.", 401);
    const tag = seat ? `seat-${seat}` : "lobby";
    let open = 0;
    for (const socket of this.ctx.getWebSockets(tag)) {
      if (socket.readyState !== WebSocket.OPEN) continue;
      const subscription = socket.deserializeAttachment() as Subscription | null;
      if (subscription && subscription.expires > now) open++;
      else closeSubscription(socket, 4001, "Renew subscription");
    }
    if (open >= (seat ? seatConnections : lobbyConnections))
      return failure("Too many room subscriptions.", 429);

    const { 0: client, 1: server } = new WebSocketPair();
    this.ctx.acceptWebSocket(server, [tag]);
    const activity = request.headers.get("X-Room-Surface") === "activity";
    server.serializeAttachment({ seat, expires, activity });
    server.send(JSON.stringify({
      v: 1,
      type: "ready",
      scope: room.record ? "match" : "lobby",
      seat,
      leaseMs: expires - now,
    }));
    return new Response(null, { status: 101, webSocket: client });
  }

  async publish(scope: "lobby" | "match", revision: number) {
    await this.queueChat();
    const sockets = this.ctx.getWebSockets();
    if (!sockets.length) return;
    await this.ctx.storage.sync();
    const frame = JSON.stringify({ v: 1, type: "changed", scope, revision });
    const now = Date.now();
    for (const socket of sockets) {
      try {
        const subscription = socket.deserializeAttachment() as Subscription | null;
        if (!subscription || subscription.expires <= now)
          closeSubscription(socket, 4001, "Renew subscription");
        else if ((subscription.activity
          ? this.env.ACTIVITY_WEBSOCKETS
          : this.env.ROOM_WEBSOCKETS) === "false")
          closeSubscription(socket, 1012, "Room events unavailable");
        else if (!subscription.seat && scope === "match")
          closeSubscription(socket, 4003, "Lobby closed");
        else if (socket.readyState === WebSocket.OPEN)
          socket.send(frame);
      } catch {
        closeSubscription(socket, 1011, "Subscription interrupted");
      }
    }
  }

  webSocketMessage(socket: WebSocket) {
    closeSubscription(socket, 1008, "Room events are read-only");
  }

  webSocketClose(socket: WebSocket) {
    closeSubscription(socket, 1000, "Subscription closed");
  }

  async alarm() {
    await this.ctx.blockConcurrencyWhile(async () => {
      const room = this.read();
      const chat = this.readChat();
      const expires = room?.expires ?? chat?.expires;
      if (expires == null) return;
      if (Date.now() >= expires) {
        this.sql.exec("DELETE FROM room");
        this.sql.exec("DELETE FROM history");
        this.sql.exec("DELETE FROM seen");
        this.sql.exec("DELETE FROM chat");
        this.engine = null;
        this.loaded = null;
        for (const socket of this.ctx.getWebSockets())
          closeSubscription(socket, 4004, "Room expired");
        return;
      }
      if (chat?.due && chat.due <= Date.now()) await this.updateChat(room, chat);
      else await this.ctx.storage.setAlarm(Math.min(expires, chat?.due ?? expires));
    });
  }

  private readChat() {
    const row = this.sql.exec<{ data: string }>("SELECT data FROM chat WHERE id = 1").toArray()[0];
    return row ? JSON.parse(row.data) as Chat : null;
  }

  private saveChat(chat: Chat) {
    this.sql.exec("INSERT OR REPLACE INTO chat VALUES (1, ?)", JSON.stringify(chat));
  }

  attachDiscordChat(room: string, channel: string, url: string, expires: number) {
    return this.ctx.blockConcurrencyWhile(async () => {
      const chat = this.readChat() ?? { room, channel, url, expires };
      if (chat.channel !== channel) return false;
      if (!chat.message && !chat.due) await this.updateChat(this.read(), chat);
      return Boolean(chat.message || chat.due);
    });
  }

  private async updateChat(room: StoredRoom | null, chat: Chat) {
    delete chat.due;
    try {
      await this.flushChat(room, chat);
    } catch {
      chat.due = Date.now() + 30_000;
      console.warn("Discord chat update will be retried.");
    }
    this.saveChat(chat);
    await this.ctx.storage.setAlarm(Math.min(room?.expires ?? chat.expires, chat.due ?? chat.expires));
  }

  private async queueChat() {
    const chat = this.readChat();
    if (!chat || chat.due) return;
    chat.due = Date.now() + 1500;
    this.saveChat(chat);
    await this.ctx.storage.setAlarm(Math.min(chat.expires, chat.due));
  }

  private async flushChat(room: StoredRoom | null, chat: Chat) {
    const config = room?.config ?? activityConfig;
    const members = room?.members ?? [];
    const subjects = members.flatMap((member) => member ? [member.session] : []);
    const users = new Map((subjects.length ? await this.accounts.chatSeats(subjects) : [])
      .map(({ subject, ...user }) => [subject, user]));
    const engine = room?.record ? await this.match(room.record) : null;
    if (room?.record && !engine) throw new Error("Could not read the scoreboard");
    const view: (MatchProjection & { placementSeat?: number }) | null = engine
      ? JSON.parse(engineCall(engine, "view", 1)) : null;
    const seats = Array.from({ length: config.players }, (_, index) => {
      const member = members[index];
      const profile = member && users.get(member.session);
      const faction = config.setup === "draft" ? "Pending draft"
        : factions.find(([id]) => id === config.factions[index])?.[1] ?? "Unassigned";
      return {
        name: member ? profile?.username || `Seat ${index + 1}` : "Open seat",
        faction,
        occupied: Boolean(member),
        ready: member?.ready ?? false,
        profile,
      };
    });
    const title = (value: string) => value.charAt(0).toUpperCase() + value.slice(1);
    const card: ChatLobby | ChatScoreboard = view ? {
      progress: view?.winner ? `Match complete · Turn ${view.turn}`
        : view?.turn ? `Turn ${view.turn}`
          : "Setup · Turn 0",
      players: seats.map(({ name, faction }, index) => {
        const player = view.players[index];
        return {
          faction: player?.faction ?? faction,
          name,
          score: player?.scoreRemoved ? null : player?.score ?? 0,
        };
      }),
    } : {
      settings: [
        `${title(config.map)} · ${title(config.setup)} setup · ${title(config.deck)} deck`,
        config.asynchronous ? "Asynchronous" : "Live",
        ...(config.setup === "draft" ? [config.factions.map((id) =>
          factions.find(([faction]) => faction === id)?.[1] ?? id).join(" · ")] : []),
        [
          ...(config.landmarks ? [`${config.landmarks} landmarks`] : []),
          ...(config.overlays ? [`${config.overlays} overlays`] : []),
          ...(config.relocateLandmark ? ["Relocate landmark"] : []),
          ...(config.wormPack && config.wormPack !== "base"
            ? [wormPacks.find(([id]) => id === config.wormPack)?.[1] ?? config.wormPack] : []),
        ].join(" · "),
      ].filter(Boolean),
      seats,
    };
    const fingerprint = JSON.stringify(card);
    if (!chat.message || chat.scoreboard !== fingerprint) {
      if ("seats" in card) card.seats = await Promise.all(seats.map(async ({ profile, ...seat }) =>
        ({ ...seat, avatar: profile ? await chatAvatar(profile) : undefined })));
      const receipt = await putChatCard(this.env, {
        ...chat, nonce: "s" + chat.room.slice(0, 12) + (chat.replaced?.slice(-10) ?? ""),
      }, card);
      if (receipt.ok) {
        const { id } = await receipt.json<{ id?: string }>();
        if (!snowflake(id)) throw new Error("Discord did not return a scoreboard message");
        chat.message = id;
        chat.scoreboard = fingerprint;
        this.saveChat(chat);
      } else if (receipt.status === 404 && chat.message) {
        chat.replaced = chat.message;
        delete chat.message;
        chat.due = Date.now() + 1500;
        return;
      } else {
        if (receipt.status === 429 || receipt.status >= 500)
          chat.due = Date.now() + await retryDelay(receipt);
        return;
      }
    }
    if (!view || view.winner) return;
    const waiting = view.keepReady?.findIndex((ready) => !ready) ?? -1;
    const seat = view.response?.responder ?? view.placementSeat ??
      (waiting >= 0 ? waiting + 1 : view.active);
    const member = members[seat - 1];
    const user = member && users.get(member.session)?.id;
    if (!snowflake(user)) return;
    const prompt = `${view.turn}/${seat}`;
    if (chat.notified === prompt) return;
    const receipt = await sendTurnMention(this.env, chat.channel, user, chat.url,
      `t${chat.room.slice(0, 12)}-${view.revision.toString(36)}`);
    if (receipt.ok) chat.notified = prompt;
    else if (receipt.status === 429 || receipt.status >= 500)
      chat.due = Date.now() + await retryDelay(receipt);
  }

  read(): StoredRoom | null {
    const row = this.sql
      .exec<{ data: string }>("SELECT data FROM room WHERE id = 1")
      .toArray()[0];
    return row ? JSON.parse(row.data) : null;
  }

  save(room: StoredRoom) {
    this.sql.exec(
      "INSERT OR REPLACE INTO room (id, data) VALUES (1, ?)",
      JSON.stringify(room),
    );
  }

  archive(room: StoredRoom, revision: number) {
    if (!room.config.asynchronous || !room.record) return;
    this.sql.exec("INSERT OR REPLACE INTO history VALUES (?, ?)", revision, room.record);
    this.sql.exec("DELETE FROM history WHERE revision < ?", revision - 15);
  }

  async history(seat: number, { after, before }: RoomRequest["body"]) {
    if (
      typeof after !== "string" || !/^\d{1,15}$/.test(after) ||
      typeof before !== "string" || !/^\d{1,15}$/.test(before)
    ) return failure("Invalid match history range.", 400);
    const records = this.sql.exec<{ revision: number; record: string }>(
      "SELECT revision, record FROM history WHERE revision > ? AND revision < ? ORDER BY revision DESC LIMIT 7",
      Number(after), Number(before),
    ).toArray().reverse();
    const baseline = this.sql.exec<{ revision: number; record: string }>(
      `SELECT revision, record FROM history WHERE revision = ?
       UNION ALL SELECT revision, record FROM seen WHERE seat = ? AND revision = ? AND record IS NOT NULL
       LIMIT 1`, Number(after), seat, Number(after),
    ).toArray()[0];
    if (baseline && baseline.revision < Number(before)) records.unshift(baseline);
    if (!records.length) return response([]);
    const engine = await loadEngine();
    return response(records.flatMap(({ record }) => {
      if (JSON.parse(engineCall(engine, "restore", record)).error) return [];
      return [JSON.parse(engineCall(engine, "view", seat))];
    }));
  }

  async lobby(room: StoredRoom, session: string | null, includeNames = true) {
    const names = includeNames
      ? new Map(
          (
            await this.accounts.seatNames(
              room.members.filter((member) => member !== null).map((member) => member.session),
            )
          ).map(({ subject, username }) => [subject, username]),
        )
      : null;
    const seats = await Promise.all(
      Array.from({ length: room.config.players }, async (_, index) => {
        const member = room.members[index];
        return {
          claimed: Boolean(member),
          ready: member?.ready ?? false,
          ...(member && names
            ? {
                name:
                  names.get(member.session) ??
                  (await this.guestName(member.session)),
              }
            : {}),
        };
      }),
    );
    return {
      revision: room.revision,
      host: Boolean(session && room.members[0]?.session === session),
      seat: session
        ? room.members.findIndex((member) => member?.session === session) + 1
        : 0,
      config: room.config,
      seats,
      started: Boolean(room.record),
      expiresAt: room.expires,
    };
  }

  async guestName(session: string) {
    const digest = await crypto.subtle.digest(
      "SHA-256",
      new TextEncoder().encode(`${this.ctx.id}:${session}`),
    );
    const code = Array.from(new Uint8Array(digest, 0, 3), (byte) =>
      byte.toString(16).padStart(2, "0"),
    )
      .join("")
      .toUpperCase();
    return `Guest ${code}`;
  }

  async match(record: string) {
    this.engine ??= await loadEngine();
    if (this.loaded !== record) {
      const restored = JSON.parse(
        engineCall(this.engine, "restore", record),
      );
      if (restored.error) return null;
      this.loaded = record;
    }
    return this.engine;
  }

  async dispatch({ operation, session, body }: RoomRequest) {
    let room = this.read();
    const shared = operation === "activity-open";
    if (operation === "create" || (shared && !room)) {
      if (!session) return failure("Guest session required.", 401);
      const expires = shared ? body.expiresAt : Date.now() + this.lifetime;
      if (typeof expires !== "number" || (shared && expires <= Date.now()))
        return failure("The Activity room expired. Open it again.", 409);
      if (room) return failure("Room ID already used.", 409);
      room = {
        config: shared ? activityConfig : defaultConfig,
        members: [{ session, ready: false }],
        expires,
        revision: 0,
        record: null,
        receipts: {},
      };
      await this.ctx.storage.setAlarm(Math.min(room.expires, this.readChat()?.due ?? room.expires));
      this.save(room);
      if (shared) await this.queueChat();
      return response(await this.lobby(room, session, !shared), 201);
    }
    if (!room || Date.now() >= room.expires)
      return failure("This invite is missing or expired.", 404);
    const index = session
      ? room.members.findIndex((member) => member?.session === session)
      : -1;
    if (operation === "lobby" || operation === "summary")
      return response(await this.lobby(room, session, operation === "lobby"));
    if (operation === "join" || shared) {
      if (index >= 0) return response(await this.lobby(room, session, !shared));
      if (room.record) return failure("The match has already started.", 409);
      let seat = body.seat;
      if (shared) {
        const vacant = room.members.findIndex((member) => !member);
        const firstOpenSeat = (vacant < 0 ? room.members.length : vacant) + 1;
        if (firstOpenSeat > room.config.players)
          return failure("The Activity lobby is full.", 409);
        seat = firstOpenSeat;
      }
      if (
        !session ||
        typeof seat !== "number" || !Number.isInteger(seat) ||
        seat < 1 ||
        seat > room.config.players
      )
        return failure("Choose an open seat.");
      if (room.members[seat - 1])
        return failure("That seat is already claimed.", 409);
      room.members[seat - 1] = { session, ready: false };
    } else {
      if (index < 0) return failure("Claim a seat to access the match.", 403);
      if (operation === "history")
        return room.config.asynchronous ? this.history(index + 1, body) : response([]);
      if (
        operation === "view" ||
        operation === "seen" ||
        operation === "action" ||
        operation === "choices"
      ) {
        if (!room.record) return failure("The match has not started.", 409);
        const engine = await this.match(room.record);
        if (!engine)
          return failure("The saved match could not be restored.", 500);
        if (operation === "view" || operation === "seen") {
          const view = JSON.parse(engineCall(engine, "view", index + 1));
          if (operation === "view") {
            if (!room.config.asynchronous) return response(view);
            const seen = this.sql.exec<{ revision: number }>("SELECT revision FROM seen WHERE seat = ?", index + 1).toArray()[0];
            return response({ ...view, seenRevision: seen?.revision ?? null });
          }
          const { revision } = body;
          if (!room.config.asynchronous || typeof revision !== "number" ||
              !Number.isSafeInteger(revision) || revision < 0 || revision > view.revision)
            return failure("Invalid seen revision.", 400);
          const record = revision === view.revision ? room.record : this.sql
            .exec<{ record: string }>("SELECT record FROM history WHERE revision = ?", revision)
            .toArray()[0]?.record ?? null;
          this.sql.exec(
            `INSERT INTO seen VALUES (?, ?, ?) ON CONFLICT(seat) DO UPDATE
             SET revision = excluded.revision, record = excluded.record
             WHERE excluded.revision > seen.revision`,
            index + 1, revision, record,
          );
          return response({});
        }
        if (operation === "choices") {
          const { revision, command, prefix = [] } = body;
          const view: ChoiceView = JSON.parse(engineCall(engine, "view", index + 1));
          if (typeof revision !== "number" || revision !== view.revision)
            return failure("This view is stale. Refresh your choices.", 409);
          const probe = (batch: string[]) =>
            engineCall(engine, "probe", index + 1, revision, batch.join("\n"));
          if (command === undefined)
            return response(actionMenu(view, probe));
          if (
            typeof command !== "string" ||
            !Array.isArray(prefix) ||
            prefix.length > 32 ||
            !prefix.every((value) => validArgument(command, value))
          )
            return failure("Invalid choice query.");
          return response(legalChoices(view, command, prefix, probe));
        }
        const { id, revision, command, args } = body;
        if (
          typeof id !== "string" ||
          !/^[a-z0-9-]{1,64}$/i.test(id) ||
          typeof revision !== "number" || !Number.isSafeInteger(revision) ||
          revision < 0 ||
          typeof command !== "string" ||
          !/^[a-z][a-z-]{0,39}$/.test(command) ||
          !Array.isArray(args) ||
          args.length > 32 ||
          !args.every((arg) => validArgument(command, arg)) ||
          [
            "undo",
            "redo",
            "view",
            "board",
            "log",
            "market",
            "jobs",
            "help",
            "discard-pile",
            "screen",
          ].includes(command)
        )
          return failure("Invalid action.");
        const action = actionText(command, args);
        const receipt = room.receipts[index];
        if (receipt?.id === id) {
          return receipt.action === action && receipt.expected === revision
            ? response({ revision: receipt.revision })
            : failure("That submission ID was already used.", 409);
        }
        const result: { error?: string; stale?: boolean } = JSON.parse(
          engineCall(engine, "action", index + 1, revision, action),
        );
        if (result.error)
          return failure(result.error, result.stale ? 409 : 422);
        // Invalidate the in-memory match until its new record has been committed.
        this.loaded = null;
        const nextRevision = room.config.asynchronous
          ? passEmptyInterrupts(engine, index + 1, revision + 1)
          : revision + 1;
        const saved = engineCall(engine, "save");
        if (!saved) return failure("The action could not be saved.", 500);
        room.record = saved;
        room.receipts[index] = {
          id,
          action,
          expected: revision,
          revision: nextRevision,
        };
        this.ctx.storage.transactionSync(() => {
          this.save(room);
          this.archive(room, nextRevision);
        });
        this.loaded = saved;
        await this.publish("match", nextRevision);
        return response({ revision: nextRevision });
      }
      if (room.record) return failure("Match settings are locked.", 409);
      if (operation === "ready") {
        if (typeof body.ready !== "boolean")
          return failure("Choose a readiness state.");
        const member = room.members[index];
        if (member) member.ready = body.ready;
      } else if (operation === "configure" || operation === "start") {
        if (index !== 0) return failure("Only the host can do that.", 403);
        if (operation === "configure") {
          if (!validConfiguration(body))
            return failure(
              rosterError(body ?? {}) ||
                "Choose a supported match configuration.",
            );
          if (room.members.slice(body.players).some(Boolean))
            return failure("A guest occupies a seat you would remove.", 409);
          const {
            players,
            map,
            deck,
            setup,
            factions,
            landmarks,
            overlays = 0,
            wormPack = "base",
            relocateLandmark = false,
            asynchronous = false,
          } = body;
          const config = {
            players,
            map,
            deck,
            setup,
            factions,
            landmarks,
            overlays,
            wormPack,
            relocateLandmark,
            ...(asynchronous ? { asynchronous } : {}),
          };
          this.engine ??= await loadEngine();
          const validation = createMatch(this.engine, 0, config);
          if (validation.error) return failure(validation.error, 422);
          room.config = config;
          room.members.length = Math.min(room.members.length, players);
          for (const member of room.members) if (member) member.ready = false;
        } else {
          if (
            room.members.filter((member) => member?.ready).length !==
            room.config.players
          )
            return failure("Every seat must be ready.", 409);
          this.engine ??= await loadEngine();
          const [seed] = crypto.getRandomValues(new Uint32Array(1));
          const result = createMatch(this.engine, seed, room.config);
          if (result.error) return failure(result.error, 422);
          room.record = engineCall(this.engine, "save");
          if (!room.record)
            return failure("The match could not be saved.", 500);
          this.loaded = null;
        }
      } else {
        return failure("Unknown room operation.", 404);
      }
    }
    room.revision++;
    this.ctx.storage.transactionSync(() => {
      this.save(room);
      if (operation === "start") this.archive(room, 0);
    });
    if (operation === "start") await this.publish("match", 0);
    else await this.publish("lobby", room.revision);
    return response(await this.lobby(room, session, !shared));
  }
}
