import { DurableObject } from "cloudflare:workers";
import { engineCall } from "../engine/bridge.mjs";
import { legalActions, actionText, legalChoices } from "../engine/choices.mjs";
import { loadEngine } from "./engine.mjs";
import { rosterError, wormPacks } from "../site/setup.mjs";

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
export function roomLifetimeMs(env) {
  const ttl = Number(env.ROOM_TTL_SECONDS);
  return Number.isSafeInteger(ttl) && ttl > 0
    ? Math.min(ttl * 1000, roomLifetime)
    : roomLifetime;
}
const defaultConfig = {
  players: 2,
  map: "campus",
  deck: "base",
  setup: "standard",
  factions: defaultRoster.slice(0, 2),
  landmarks: 0,
  overlays: 0,
  wormPack: "base",
};

function response(value, status = 200) {
  return Response.json(value, {
    status,
    headers: { "Cache-Control": "no-store" },
  });
}

function failure(error, status = 400) {
  return response({ error }, status);
}

function validArgument(command, value) {
  return (
    typeof value === "string" &&
    (/^[a-z0-9-]{1,40}$/i.test(value) ||
      (command === "att" && /^[1-4]:(?:compute|storage|network)$/.test(value)))
  );
}

function validConfiguration(config) {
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
  } = config;
  return (
    [2, 3, 4].includes(players) &&
    maps.includes(map) &&
    decks.includes(deck) &&
    ["standard", "advanced", "draft"].includes(setup) &&
    [0, 1, 2].includes(landmarks) &&
    (setup !== "standard" || landmarks === 0) &&
    typeof relocateLandmark === "boolean" &&
    (!relocateLandmark ||
      (landmarks > 0 && ["firewall", "switchboard"].includes(map))) &&
    Number.isInteger(overlays) &&
    overlays >= 0 &&
    overlays <= 7 &&
    wormPacks.some(([id]) => wormPack === id) &&
    !rosterError({ players, setup, factions, wormPack })
  );
}

function createMatch(engine, seed, config) {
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

export class Room extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.lifetime = roomLifetimeMs(env);
    this.sql = ctx.storage.sql;
    this.accounts = env.ACCOUNTS.getByName("accounts");
    this.sql.exec(
      "CREATE TABLE IF NOT EXISTS room (id INTEGER PRIMARY KEY, data TEXT NOT NULL)",
    );
    this.engine = null;
    this.loaded = null;
  }

  async fetch(request) {
    const event = await request.json();
    return this.ctx.blockConcurrencyWhile(() => this.dispatch(event));
  }

  async alarm() {
    const room = this.read();
    if (room && Date.now() >= room.expires) {
      this.sql.exec("DELETE FROM room");
      this.engine = null;
      this.loaded = null;
    } else if (room) {
      await this.ctx.storage.setAlarm(room.expires);
    }
  }

  read() {
    const row = this.sql
      .exec("SELECT data FROM room WHERE id = 1")
      .toArray()[0];
    return row ? JSON.parse(row.data) : null;
  }

  save(room) {
    this.sql.exec(
      "INSERT OR REPLACE INTO room (id, data) VALUES (1, ?)",
      JSON.stringify(room),
    );
  }

  async lobby(room, session, includeNames = true) {
    const names = includeNames
      ? new Map(
          (
            await this.accounts.seatNames(
              room.members.filter(Boolean).map((member) => member.session),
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

  async guestName(session) {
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

  async match(room) {
    this.engine ??= await loadEngine();
    if (this.loaded !== room.record) {
      const restored = JSON.parse(
        engineCall(this.engine, "restore", room.record),
      );
      if (restored.error) return null;
      this.loaded = room.record;
    }
    return this.engine;
  }

  async dispatch({ operation, session, body }) {
    let room = this.read();
    if (operation === "create" || operation === "activity-open") {
      if (!session) return failure("Guest session required.", 401);
      const shared = operation === "activity-open";
      if (shared && body.expiresAt <= Date.now())
        return failure("The Activity room expired. Open it again.", 409);
      if (room) {
        if (!shared) return failure("Room ID already used.", 409);
        return response(await this.lobby(room, session, false));
      }
      room = {
        config: shared
          ? { ...defaultConfig, players: 4, factions: defaultRoster.slice(0, 4) }
          : defaultConfig,
        members: [{ session, ready: false }],
        expires: shared ? body.expiresAt : Date.now() + this.lifetime,
        revision: 0,
        record: null,
        receipts: {},
      };
      await this.ctx.storage.setAlarm(room.expires);
      this.save(room);
      return response(await this.lobby(room, session), 201);
    }
    if (!room || Date.now() >= room.expires)
      return failure("This invite is missing or expired.", 404);
    const index = session
      ? room.members.findIndex((member) => member?.session === session)
      : -1;
    if (operation === "lobby" || operation === "summary")
      return response(await this.lobby(room, session, operation === "lobby"));
    if (operation === "join") {
      if (index >= 0) return response(await this.lobby(room, session));
      if (room.record) return failure("The match has already started.", 409);
      if (
        !session ||
        !Number.isInteger(body.seat) ||
        body.seat < 1 ||
        body.seat > room.config.players
      )
        return failure("Choose an open seat.");
      if (room.members[body.seat - 1])
        return failure("That seat is already claimed.", 409);
      room.members[body.seat - 1] = { session, ready: false };
    } else {
      if (index < 0) return failure("Claim a seat to access the match.", 403);
      if (
        operation === "view" ||
        operation === "action" ||
        operation === "choices"
      ) {
        if (!room.record) return failure("The match has not started.", 409);
        const engine = await this.match(room);
        if (!engine)
          return failure("The saved match could not be restored.", 500);
        if (operation === "view") {
          return response(JSON.parse(engineCall(engine, "view", index + 1)));
        }
        if (operation === "choices") {
          const { revision, command, prefix = [] } = body;
          const view = JSON.parse(engineCall(engine, "view", index + 1));
          if (revision !== view.revision)
            return failure("This view is stale. Refresh your choices.", 409);
          const probe = (batch) =>
            engineCall(engine, "probe", index + 1, revision, batch.join("\n"));
          if (command === undefined)
            return response({ revision, actions: legalActions(view, probe) });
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
          !Number.isSafeInteger(revision) ||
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
        const result = JSON.parse(
          engineCall(engine, "action", index + 1, revision, action),
        );
        if (result.error)
          return failure(result.error, result.stale ? 409 : 422);
        // Invalidate the in-memory match until its new record has been committed.
        this.loaded = null;
        const saved = engineCall(engine, "save");
        if (!saved) return failure("The action could not be saved.", 500);
        room.record = saved;
        room.receipts[index] = {
          id,
          action,
          expected: revision,
          revision: revision + 1,
        };
        this.save(room);
        this.loaded = saved;
        return response({ revision: revision + 1 });
      }
      if (room.record) return failure("Match settings are locked.", 409);
      if (operation === "ready") {
        if (typeof body.ready !== "boolean")
          return failure("Choose a readiness state.");
        room.members[index].ready = body.ready;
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
    this.save(room);
    return response(await this.lobby(room, session));
  }
}
