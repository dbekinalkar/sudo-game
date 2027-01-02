import { z } from "zod";

const unsigned = z.int().nonnegative();
const seat = z.int().min(1).max(4);
const revision = unsigned;
const command = z.string().regex(/^[a-z][a-z-]{0,39}$/);
const argument = z.string().max(40);

export const accountSchema = z.looseObject({
  discord: z.boolean().optional(),
  signedIn: z.boolean(),
  canCreateRoom: z.boolean().optional(),
  stagingAllowed: z.boolean().optional(),
  discordId: z.string().nullable().optional(),
  discordUsername: z.string().nullable().optional(),
  discordAvatar: z.string().nullable().optional(),
  guest: z.boolean().optional(),
  linked: z.boolean().optional(),
});

const config = z.looseObject({
  players: z.int().min(2).max(4),
  map: z.string(),
  deck: z.string(),
  setup: z.string(),
  factions: z.array(z.string()),
  landmarks: unsigned,
  overlays: unsigned.optional(),
  wormPack: z.string().optional(),
  relocateLandmark: z.boolean().optional(),
  asynchronous: z.boolean().optional(),
});

export const lobbySchema = z
  .looseObject({
    revision,
    seat: z.int().min(0).max(4),
    started: z.boolean(),
    host: z.boolean().optional(),
    config: config.optional(),
    seats: z
      .array(
        z.looseObject({
          claimed: z.boolean(),
          ready: z.boolean(),
          name: z.string().optional(),
        }),
      )
      .optional(),
    expiresAt: unsigned.optional(),
  })
  .refine(
    (lobby) => lobby.started || (lobby.config != null && lobby.seats != null),
    {
      message: "An open lobby must have settings and seats.",
    },
  );

export const roomsSchema = z.looseObject({
  rooms: z.array(
    z.looseObject({
      id: z.string(),
      map: z.string(),
      deck: z.string(),
      seat,
      host: z.boolean(),
      claimed: unsigned,
      capacity: unsigned,
      started: z.boolean(),
    }),
  ),
  next: z.string().nullable().optional(),
});

export const cardSchema = z.looseObject({
  id: unsigned,
  name: z.string(),
  suit: z.string(),
});

export const playerSchema = z.looseObject({
  seat,
  faction: z.string(),
  profile: z.string().optional(),
  score: z.int(),
  scoreRemoved: z.boolean(),
  handCount: unsigned,
  reserve: unsigned.optional(),
  processReserve: unsigned.optional(),
  repoCount: unsigned.optional(),
  maintainers: unsigned.optional(),
  samples: unsigned.optional(),
  effects: z.array(cardSchema),
});

const matchResult = z.looseObject({
  frame: unsigned,
  text: z.string(),
  changes: z.array(
    z.looseObject({
      kind: z.string(),
      from: z.string().optional(),
      site: z.string().optional(),
      payment: z.array(z.string()).optional(),
      label: z.string().optional(),
      dice: z.array(unsigned).optional(),
      count: z.int().optional(),
      pointsLost: unsigned.optional(),
    }),
  ),
});

const draftCard = z.looseObject({
  faction: z.string(),
  profile: z.string().optional(),
  cells: z.array(z.string()).optional(),
  locked: z.boolean().optional(),
});

export const matchSchema = z.looseObject({
  revision,
  seenRevision: revision.nullable().optional(),
  seat,
  active: seat,
  phase: z.enum(["Init", "Run", "Sync"]).optional(),
  step: z.string().optional(),
  hand: z.array(cardSchema),
  players: z.array(playerSchema).min(2).max(4),
  turn: unsigned,
  round: unsigned,
  winner: seat.optional(),
  firstTurnFrame: unsigned.optional(),
  results: z.array(matchResult).optional(),
  keepReady: z.array(z.boolean()).optional(),
  draftPlacement: draftCard.optional(),
  actionsSpent: unsigned.optional(),
  actionLimit: unsigned.optional(),
  map: z.string(),
  nodes: z.array(
    z.looseObject({
      id: z.string(),
      suit: z.string(),
      ruler: unsigned,
      headquarters: z.boolean(),
      processes: z.array(unsigned),
      slots: z.array(
        z
          .looseObject({
            name: z.string(),
            owner: seat.optional(),
            activated: z.boolean().optional(),
          })
          .nullable(),
      ),
      landmarks: z.array(z.string()),
      tokens: z.array(z.looseObject({ name: z.string(), faction: z.string() })),
      licenses: unsigned,
      adopted: z.boolean(),
      bricked: z.boolean(),
    }),
  ),
  links: z.array(
    z.looseObject({
      from: z.string(),
      to: z.string(),
      kind: z.enum(["open", "closed", "backbone", "bridge", "barrier"]),
    }),
  ),
  regions: z.array(
    z.looseObject({ id: z.string(), adjacent: z.array(z.string()) }),
  ),
  commands: z.string(),
  log: z.string(),
  response: z
    .looseObject({
      responder: seat,
      node: z.string().optional(),
      step: z.string(),
    })
    .nullish(),
});

export const choiceOptionSchema = z.looseObject({
  value: argument,
  label: z.string(),
  site: z.string().optional(),
  suit: z.string().optional(),
  modules: z.array(z.string()).optional(),
  anchor: z.string().optional(),
  moduleSlot: unsigned.optional(),
  card: unsigned.optional(),
  abend: z.boolean().optional(),
});

export const choicesSchema = z.looseObject({
  revision,
  complete: z.boolean(),
  options: z.array(choiceOptionSchema),
  label: z.string().optional(),
});

export const actionMenuSchema = z.looseObject({
  revision,
  actions: z.array(command),
  spaceXOperations: z
    .array(z.looseObject({ value: argument, legal: z.boolean() }))
    .optional(),
});

export const actionSchema = z.looseObject({
  id: z.string().regex(/^[a-z0-9-]{1,64}$/i),
  revision,
  command,
  args: z.array(argument).max(32),
});

export const savedSetupDraftSchema = z.object({
  revision,
  command,
  prefix: z.array(argument),
  labels: z.array(z.string()),
  sites: z.array(z.string().nullable()),
});

const choiceQuerySchema = z.looseObject({
  revision,
  command: command.optional(),
  prefix: z.array(argument).max(32).optional(),
});

export const errorSchema = z.looseObject({ error: z.string() });

const receipt = z.looseObject({ revision });
const roomPath = /^\/api\/v1\/rooms\/[a-f0-9]{32}\/(\w+)$/;

export type Account = z.infer<typeof accountSchema>;
export type Rooms = z.infer<typeof roomsSchema>;
export type Lobby = z.infer<typeof lobbySchema>;
export type MatchProjection = z.infer<typeof matchSchema>;
export type ActionMenu = z.infer<typeof actionMenuSchema>;
export type LegalChoices = z.infer<typeof choicesSchema>;
export type ChoiceOption = z.infer<typeof choiceOptionSchema>;
export type Action = z.infer<typeof actionSchema>;
export type ChoiceQuery = z.infer<typeof choiceQuerySchema>;

export class ProtocolError extends Error {
  constructor(path: string, kind: "request" | "response") {
    super(`The game ${kind} could not be read (${path}).`);
    this.name = "ProtocolError";
  }
}

export function checkRequest(path: string, body: unknown) {
  const name = roomPath.exec(path.split("?")[0])?.[1];
  const schema =
    name === "action"
      ? actionSchema
      : name === "choices"
        ? choiceQuerySchema
        : null;
  if (schema && !schema.safeParse(body).success)
    throw new ProtocolError(path, "request");
}

export function checkResponse(path: string, body: unknown, data: unknown) {
  const name = path.split("?")[0];
  const endpoint = roomPath.exec(name)?.[1];
  const schema =
    name === "/api/v1/auth"
      ? accountSchema
      : name === "/api/v1/rooms"
        ? body === undefined
          ? roomsSchema
          : lobbySchema
        : endpoint === "view"
          ? matchSchema
          : endpoint === "history"
            ? z.array(matchSchema)
            : endpoint === "choices"
              ? (body as ChoiceQuery | undefined)?.command
                ? choicesSchema
                : actionMenuSchema
              : endpoint === "action"
                ? receipt
                : endpoint &&
                    ["lobby", "join", "ready", "start", "configure"].includes(
                      endpoint,
                    )
                  ? lobbySchema
                  : null;
  if (schema && !schema.safeParse(data).success)
    throw new ProtocolError(name, "response");
  return data;
}
