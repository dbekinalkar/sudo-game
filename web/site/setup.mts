type Faction = [id: string, name: string, reach: number, militant?: boolean];

export const factions: Faction[] = [
  ["microsoft", "Microsoft", 10, true],
  ["ibm", "IBM", 7, true],
  ["gnu", "GNU", 3],
  ["virus", "Virus", 2],
  ["worm", "Worm", 5],
  ["aws", "AWS", 8, true],
  ["att", "AT&T", 5],
  ["botnet", "Botnet", 3],
  ["swarm", "AI Swarm", 9, true],
  ["scale", "Scale AI", 8, true],
  ["spacex", "SpaceX", 7, true],
  ["crowdstrike", "CrowdStrike", 4],
  ["bears", "Dancing Bears", 4],
  ["worm-two", "Worm 2", 2],
];
export const factionById = new Map(factions.map((entry) => [entry[0], entry]));
export const setupModes: [string, string, string][] = [
  ["standard", "Standard", "Choose factions and use Standard placement."],
  [
    "advanced",
    "Advanced fixed lineup",
    "Use Standard placement with optional landmarks and a private keep-three starting hand.",
  ],
  [
    "draft",
    "Advanced draft",
    "Draft a faction, use its Advanced placement card, then keep three starting cards privately.",
  ],
];
export const wormPacks: [string, string][] = [
  ["base", "Base · Thief, Recycler, Ranger"],
  ["att", "AT&T · Adds Vagrant, Arbiter, Saboteur"],
  ["worm", "Worm Pack · Adds Adventurer, Jumper, Ronin"],
  ["frontiers", "Frontiers · Adds Cheat, Gladiator, Jailor"],
  ["all", "All 12 profiles"],
];
export const hasAttPack = (pack: unknown) => pack === "att" || pack === "all";
export const isMilitant = (id: string) => Boolean(factionById.get(id)?.[3]);

type Roster = {
  players?: unknown;
  setup?: unknown;
  factions?: unknown;
  wormPack?: unknown;
};

export function rosterError({
  players,
  setup,
  factions: roster,
  wormPack = "base",
}: Roster) {
  if (!Array.isArray(roster) || roster.some((id) => !factionById.has(id)))
    return "Choose supported factions.";
  if (new Set(roster).size !== roster.length)
    return "Choose distinct factions. Use Worm 2 for the second Worm.";
  const worms = roster.includes("worm");
  if (roster.includes("worm-two") && (!worms || !hasAttPack(wormPack)))
    return "Worm 2 needs Worm and the AT&T pack.";
  if (
    worms &&
    roster.includes("bears") &&
    (setup !== "draft" || !hasAttPack(wormPack))
  )
    return "Worm and Dancing Bears can share an Advanced draft with the AT&T pack.";
  if (setup !== "draft")
    return roster.length === players ? "" : "Choose one faction per seat.";
  if (players === 2)
    return roster.length >= 3 && roster.every(isMilitant)
      ? ""
      : "A two-seat draft needs at least three eligible militants.";
  return roster.length > Number(players) && roster.some(isMilitant)
    ? ""
    : "A draft needs at least one militant and one more faction than seats.";
}
type PlacementMap = {
  links: readonly { from: string; to: string; kind: string }[];
  nodes: readonly { id: string; headquarters?: unknown }[];
};

export function awsSetupDistribution(view: PlacementMap, home: string) {
  const neighbors = [...new Set(view.links.flatMap(({ from, to, kind }) =>
    kind !== "open" ? [] : from === home ? [to] : to === home ? [from] : [],
  ))].filter((id) => !view.nodes.find((node) => node.id === id)?.headquarters);
  return {
    neighbors,
    minimum: neighbors.length ? Math.floor(5 / neighbors.length) : 0,
    extras: neighbors.length ? 5 % neighbors.length : 0,
  };
}
