import { actionNames } from "../site/action-names.mts";
import { awsSetupDistribution, factions } from "../site/setup.mts";
import {
  expansionRows,
  expansionField,
  expansionLabel,
  offeredVerbs,
} from "./expansion-choices.mts";
import type { ChoiceDomain, ChoiceOption, ChoiceProbe, ChoiceView } from "./choice-view.mts";

export { actionNames } from "../site/action-names.mts";
// Candidate domains come from the seat projection. The engine checks whole
// commands so a prefix is offered only when it has a legal completion.
const columns = ["recruit", "move", "battle", "build"];
const operators = ["compiler", "provisioning", "strike", "salvage"];
const suits = ["Compute", "Storage", "Network"];
const damage = ["slot1", "slot2", "slot3", "license", "hq", "adoption"];
const factionId = new Map(factions.map(([id, name]) => [name, id]));
const cellProfiles = [
  "thief",
  "builder",
  "ranger",
  "vagrant",
  "arbiter",
  "scoundrel",
  "adventurer",
  "runner",
  "ronin",
  "cheat",
  "gladiator",
  "shield",
];
const prices = ["1", "2", "3", "4"];
const simple = new Set([
  "end",
  "pass",
  "draw",
  "setup-gnu",
  "scan",
  "steal",
  "retry-attack",
  "storage-hub",
  "brick",
]);
const steps: Record<string, string[]> = {
  "setup-microsoft": [
    "Headquarters",
    "License Generator",
    "Build Server",
    "Deployment Server",
  ],
  "setup-ibm": ["Mainframe corner", "Operator"],
  "setup-virus": ["Host corner", "Target suit"],
  "setup-worm": ["Worm profile", "Off-grid region"],
  instigate: ["Attacker", "Defender"],
  improvise: ["Subroutine", "Reward", "Inventory module", "Cost slot"],
  con: ["Subroutine", "Reward", "Inventory module", "Inventory module"],
  jump: ["Clearing"],
  duel: ["Defender", "Inventory module"],
  coerce: ["Card payment", "Module type"],
  "worm-battle": ["Use ability"],
  host: ["Host module"],
  "worm-damage": ["Inventory module"],
  refresh: ["Inventory module"],
  repair: ["Inventory module"],
  "trim-worm": ["Inventory module"],
  hideout: ["Inventory module"],
  subroutine: ["Subroutine", "Reward"],
  aid: ["Inventory module", "Card to give", "Module type"],
  "setup-aws": ["Gateway clearing"],
  copyleft: ["Matching card or reveal"],
  "setup-att": [
    "First backbone clearing",
    "Second backbone clearing",
    "Third backbone clearing",
    "Fourth backbone clearing",
    "Data price",
    "Transit price",
    "Lease price",
  ],
  "setup-botnet": [
    "Compute clearing",
    "Storage clearing",
    "Network clearing",
    "Homeland clearing",
    "Payload",
  ],
  "setup-swarm": ["Orchestrator clearing"],
  "setup-scale": ["First homeland clearing", "Second homeland clearing"],
  "setup-spacex": ["StarLink clearing"],
  "setup-crowdstrike": ["Homeland clearing", "Post clearing"],
  "setup-bears": [
    "First Cell profile",
    "Off-grid region",
    "Second Cell profile",
    "Off-grid region",
    "Third Cell profile",
    "Off-grid region",
  ],
  keep: ["First card", "Second card", "Third card"],
  draft: ["Faction"],
  battle: ["Clearing", "Defender"],
  move: ["Origin", "Destination", "Processes"],
  march: [
    "Origin",
    "Destination",
    "Processes",
    "Second origin",
    "Second destination",
    "Processes",
  ],
  shuttle: ["Origin", "Destination", "Processes"],
  job: ["Job", "Clearing or origin", "Destination", "Processes"],
  build: [
    "Service",
    "Clearing",
    "License from",
    "License from",
    "License from",
    "License from",
  ],
  submit: ["Card", "Job column"],
  compile: ["Card", "Payment clearing", "Payment or effect choice"],
  interrupt: ["Interrupt card"],
  issue: ["Card", "Clearing"],
  casualties: ["Piece to lose"],
  "open-link": ["Origin", "Destination", "Card payment"],
  "place-landmark": ["Clearing"],
};

Object.assign(steps, {
  admin: ["Root card"],
  gift: ["Gift card"],
  discard: ["Card to discard"],
  commit: ["Source card"],
  train: ["Card to spend"],
  restore: ["Restore card"],
  "restore-next": ["Clearing"],
  "gnu-order": ["Next effect"],
  "init-order": ["Init effect card"],
  "pre-roll": ["Battle effect card"],
  "effect-order": ["Next responder"],
  "effect-cards": ["Effect card", "Selected card"],
  effects: ["Battle effect card"],
  "storage-order": ["Next responder"],
  exception: ["Exception Handler payment"],
  "take-monopoly": ["Monopoly card", "Card payment"],
  "activate-monopoly": ["Monopoly card", "Coalition partner"],
  "claim-monopoly": ["Available Monopoly card", "Activation"],
  "open-link": ["Origin", "Destination", "Card payment"],
  recruit: ["Clearing"],
  organize: ["Clearing"],
  convert: ["Clearing"],
  replace: ["Clearing", "Service slot"],
  use: ["Effect card", "Clearing or origin", "Destination", "Processes"],
  licenses: ["License Generator clearing"],
  "roll-out": ["Deployment Server clearing"],
  "cold-start": ["Mainframe clearing"],
  "worm-move": ["Clearing or region"],
  hop: ["Clearing or region"],
  deploy: ["Origin", "Destination", "Processes"],
  "network-hub": ["Card payment", "Defender"],
  "peering-hub": ["Card payment", "Destination"],
  "black-market": ["Card payment", "Card payment"],
  raid: ["Clearing or origin", "Destination", "Processes", "Raid battle"],
  infect: ["Card payment", "Clearing"],
  replicate: ["Card payment", "Clearing"],
  distribute: ["Clearing", "Source card", "Source card", "Source card"],
  "clean-install": ["Clearing", "Source card", "Source card"],
  orchestrate: ["Card payment", "Clearing", "Defender"],
  hijack: ["Effect card", "Card payment", "Clearing"],
  batch: ["Origin", "Destination", "Processes"],
  pipeline: ["Effect card", "Origin", "Destination", "Processes"],
  worker: [
    "Effect card",
    "Card payment",
    "Action",
    "Clearing or origin",
    "Destination",
    "Processes",
  ],
  "link-module": [
    "Effect card",
    "Module payment",
    "Action",
    "Clearing or origin",
    "Destination",
    "Processes",
  ],
  terminate: ["Piece to remove"],
});
const one = (values: (string | number)[]) => values.map((value) => [String(value)]);
const product = (...sources: (string | number)[][]): string[][] =>
  sources.reduce<string[][]>(
    (rows, values) =>
      rows.flatMap((row) => values.map((value) => [...row, String(value)])),
    [[]],
  );
const choose = (items: (string | number)[], size: number, index = 0): string[][] => {
  if (size === 0) return [[]];
  const rows = [];
  for (let i = index; i <= items.length - size; i++) {
    if (i > index && items[i] === items[i - 1]) continue;
    for (const suffix of choose(items, size - 1, i + 1))
      rows.push([String(items[i]), ...suffix]);
  }
  return rows;
};
const sizes = (values: (string | number)[], min: number, max: number) =>
  Array.from(
    { length: Math.max(0, Math.min(max, values.length) - min + 1) },
    (_, i) => i + min,
  ).flatMap((n) => choose(values, n));

function unchosen(items: (string | number)[], prefix: string[]) {
  const remaining = items.map(String);
  for (const value of prefix) {
    const index = remaining.indexOf(value);
    if (index === -1) return null;
    remaining.splice(index, 1);
  }
  return remaining;
}

function fixedSizeChoices(items: (string | number)[], prefix: string[], count: number) {
  const remaining = unchosen(items, prefix);
  if (!remaining || prefix.length > count) return [];
  if (prefix.length === count) return [prefix];
  return [...new Set(remaining)].flatMap((next) =>
    choose(remaining.toSpliced(remaining.indexOf(next), 1), count - prefix.length - 1).map(
      (tail) => [...prefix, next, ...tail],
    ),
  );
}

function domain(view: ChoiceView): ChoiceDomain {
  const nodes = view.nodes.map((node) => node.id);
  const seats = view.players.map((player) => String(player.seat));
  const hand = view.hand.map((card) => String(card.id));
  const effects = view.players[view.seat - 1].effects.map((card) =>
    String(card.id),
  );
  const repo = (view.sources ?? []).map((card) => String(card.id));
  const publicCards = [
    ...effects,
    ...view.discard.map((card) => String(card.id)),
  ];
  const pieces = view.nodes.filter((node) => node.processes[view.seat - 1]);
  const possibilities = pieces.flatMap((node) =>
    nodes
      .filter((to) => to !== node.id)
      .flatMap((to) =>
        Array.from({ length: node.processes[view.seat - 1] }, (_, index) => [
          node.id,
          to,
          String(index + 1),
        ]),
      ),
  );
  const routes = view.moves
    ? view.moves.flatMap(({ from, to, max }) =>
        Array.from({ length: max }, (_, index) => [
          from,
          to,
          String(index + 1),
        ]),
      )
    : possibilities;
  return {
    nodes,
    seats,
    hand,
    effects,
    repo,
    publicCards,
    possibilities,
    routes,
  };
}

function* movementPairs(routes: string[][], prefix: string[], view: ChoiceView) {
  for (const route of routes) {
    yield route;
    // The first move can open routes for the second. Candidate expansion is
    // deferred until the first move is selected.
    if (
      prefix.length < 3 ||
      !prefix.slice(0, 3).every((value, i) => route[i] === value)
    )
      continue;
    const [from, to, count] = route;
    for (const node of view.nodes) {
      const available =
        node.processes[view.seat - 1] +
        (node.id === to ? Number(count) : 0) -
        (node.id === from ? Number(count) : 0);
      for (const destination of view.nodes) {
        if (destination.id === node.id) continue;
        for (let count = 1; count <= available; count++)
          yield [...route, node.id, destination.id, String(count)];
      }
    }
  }
}

// These dimensions have independent rules. Probe one completion per next
// choice instead of materializing every possible ordering.
function setupWitnesses(domains: string[][], prefix: string[], distinct = false) {
  if (prefix.length === domains.length) return [prefix];
  return domains[prefix.length].flatMap((value) => {
    const candidate = [...prefix, value];
    for (let index = 0; index < domains.length; index++) {
      const domain = domains[index];
      if (index >= candidate.length) {
        const next = domain.find(
          (item) => !distinct || !candidate.includes(item),
        );
        if (next == null) return [];
        candidate.push(next);
      } else if (
        !domain.includes(candidate[index]) ||
        (distinct && candidate.slice(0, index).includes(candidate[index]))
      ) {
        return [];
      }
    }
    return [candidate];
  });
}

function compileRows(view: ChoiceView, domain: ChoiceDomain, prefix: string[]) {
  const { nodes, hand, effects, possibilities, seats } = domain;
  const owned = view.nodes.filter(
    (node) =>
      node.slots.some((s) => s?.owner === view.seat) ||
      node.ruler === view.seat ||
      view.players[view.seat - 1].pawn === node.id ||
      node.tokens?.some(
        (token) => token.faction === view.players[view.seat - 1].faction,
      ) ||
      view.spacex?.deployment === node.id,
  );
  const sites = [
    ...new Set([
      ...owned.map((node) => node.id),
      ...view.nodes
        .filter((n) => n.landmarks.includes("Compute Hub"))
        .map((n) => n.id),
    ]),
  ];
  const copies = sites.flatMap((site) => Array<string>(4).fill(site));
  return view.hand
    .filter(
      (card) =>
        (!card.interrupt || card.suit === "Orbital") &&
        (!prefix.length || String(card.id) === prefix[0]),
    )
    .flatMap((card) => {
      const id = String(card.id);
      const cost = card.cost ?? card.icons ?? 0;
      const orbital = card.suit === "Orbital";
      const sites = orbital
        ? view.nodes
            .filter((node) =>
              node.tokens?.some(
                ({ name }) => name === "StarLink" || name === "StarShield",
              ),
            )
            .map(({ id }) => id)
        : copies;
      const lists = view.downlinkCard === card.id ? [[]] : choose(sites, cost);
      if (card.name === "Process Fork")
        return lists.flatMap((payment) =>
          nodes.map((node) => [id, ...payment, "at", node]),
        );
      if (card.name === "Package Theft")
        return lists.flatMap((payment) =>
          product(hand, effects).map((trade) => [
            id,
            ...payment,
            "trade",
            ...trade,
          ]),
        );
      if (card.name === "Phased Array")
        return lists.flatMap((payment) =>
          possibilities.map((move) => [id, ...payment, "move", ...move]),
        );
      if (card.name === "Global Coverage")
        return lists.flatMap((payment) =>
          product(
            nodes,
            seats.filter((seat) => Number(seat) !== view.seat),
          ).map(([site, defender]) => [
            id,
            ...payment,
            "battle",
            site,
            defender,
          ]),
        );
      return lists.map((payment) => [id, ...payment]);
    });
}

function candidates(command: string, view: ChoiceView, prefix: string[]): Iterable<string[]> {
  const context = domain(view);
  const {
    nodes,
    seats,
    hand,
    effects,
    repo,
    publicCards,
    possibilities,
    routes,
  } = context;
  const cards = [...new Set([...hand, ...effects])];
  const modules = Array.from({ length: view.wormModules ?? 0 }, (_, index) =>
    String(index + 1),
  );
  if (simple.has(command)) return [[]];
  switch (command) {
    case "draft":
      return one(
        view.draft
          ?.filter((card) => !card.locked)
          .map((card) => factionId.get(card.faction))
          .filter((id) => id !== undefined) ?? [],
      );
    case "setup-ibm":
      return product(
        (view.placement ?? []).map((site) => site.node),
        operators,
      );
    case "setup-virus":
      return product(
        (view.placement ?? []).map((site) => site.node),
        suits,
      );
    case "setup-microsoft":
      return (view.placement ?? []).flatMap((site) => {
        const neighbors = view.draftPlacement
          ? nodes
          : [
              site.node,
              ...view.links
                .filter(
                  (e) =>
                    e.kind === "open" &&
                    (e.from === site.node || e.to === site.node),
                )
                .map((e) => (e.from === site.node ? e.to : e.from)),
            ];
        if (prefix.length && site.node !== prefix[0]) return [];
        return product([site.node], neighbors, neighbors, neighbors).filter(
          (row) =>
            !view.draftPlacement ||
            (new Set(row.slice(1)).size === 3 && row.slice(1).includes(row[0])),
        );
      });
    case "setup-worm":
      return product(
        view.draftPlacement?.profile
          ? [view.draftPlacement.profile]
          : (view.wormProfiles ?? ["thief", "recycler", "ranger"]),
        view.regions.map((region) => region.id),
      );
    case "setup-aws":
      if (!view.draftPlacement) return one(nodes);
      return (prefix.length ? [prefix[0]] : nodes).flatMap((home) => {
        const { neighbors, extras } = awsSetupDistribution(view, home);
        if (!neighbors.length) return [];
        const distribute = (chosen: string[]): string[][] =>
          chosen.length === extras
            ? [[home, ...chosen]]
            : neighbors.filter((node) => !chosen.includes(node))
                .flatMap((node) => distribute([...chosen, node]));
        if (prefix.length > 1 &&
            (new Set(prefix.slice(1)).size !== prefix.length - 1 ||
             prefix.slice(1).some((id) => !neighbors.includes(id)) ||
             prefix.length - 1 > extras))
          return [];
        return distribute(prefix.slice(1));
      });
    case "setup-swarm":
    case "setup-spacex":
      return one(nodes);
    case "setup-scale":
    case "setup-crowdstrike":
      return product(nodes, nodes);
    case "setup-att": {
      const backbone = [
        ...new Set(
          view.links
            .filter((edge) => edge.kind === "backbone")
            .flatMap(({ from, to }) => [from, to]),
        ),
      ];
      const starts = backbone.filter(
        (id) => !view.nodes.find((node) => node.id === id)?.headquarters,
      );
      return setupWitnesses(
        [...Array<string[]>(4).fill(starts), prices, prices, prices],
        prefix,
      );
    }
    case "setup-botnet": {
      const locations = suits.map((suit) =>
        view.nodes
          .filter((node) => node.suit === suit && !node.headquarters)
          .map((node) => node.id),
      );
      if (view.draftPlacement)
        locations.push(
          nodes.filter(
            (id) => !view.nodes.find((node) => node.id === id)?.headquarters,
          ),
          ["ddos", "lockout", "blackmail", "phishing"],
        );
      return product(...locations);
    }
    case "setup-bears": {
      const profiles =
        view.draftPlacement?.cells?.map((name) => name.toLowerCase()) ??
        cellProfiles;
      const regions = view.regions.map(({ id }) => id);
      return setupWitnesses(
        [profiles, regions, profiles, regions, profiles, regions],
        prefix,
        true,
      );
    }
    case "keep":
      return product(hand, hand, hand).filter((row) => new Set(row).size === 3);
    case "move":
      return routes;
    case "march":
      return movementPairs(routes, prefix, view);
    case "deploy":
      return possibilities;
    case "shuttle":
      return possibilities.filter(([origin]) =>
        view.nodes.find((n) => n.id === origin)?.landmarks.includes("Shuttle"),
      );
    case "battle":
      return (
        view.targets?.map(({ node, defender }) => [node, String(defender)]) ??
        product(
          nodes,
          seats.filter((s) => Number(s) !== view.seat),
        )
      );
    case "job": {
      const current = view.ibm?.next?.toLowerCase();
      const jobs =
        view.ibm?.jobs
          .filter((job) => job.column.toLowerCase() === current && !job.done)
          .map((job) => String(job.index)) ?? [];
      if (current === "move")
        return [
          ...one(jobs),
          ...jobs.flatMap((index) =>
            possibilities.map((route) => [index, ...route]),
          ),
        ];
      if (current === "battle")
        return [
          ...one(jobs),
          ...product(
            jobs,
            nodes,
            seats.filter((seat) => Number(seat) !== view.seat),
          ),
        ];
      return [...one(jobs), ...product(jobs, nodes)];
    }
    case "submit":
      return product(hand, columns);
    case "operator":
      return one(operators);
    case "open-link":
      return view.links
        .filter((edge) => edge.kind === "closed")
        .flatMap((e) => product([e.from], [e.to], hand));
    case "build": {
      const payments = view.nodes.flatMap((node) =>
        Array<string>(node.licenses ?? 0).fill(node.id),
      );
      const targets = view.nodes
        .filter((node) => node.slots.includes(null))
        .map((node) => node.id);
      return product(["license", "server", "update"], targets)
        .filter((row) =>
          prefix.slice(0, 2).every((value, i) => value === row[i]),
        )
        .flatMap((row) =>
          sizes(payments, 0, 4).map((payment) => [...row, ...payment]),
        );
    }
    case "compile":
      return compileRows(view, context, prefix);
    case "take-monopoly":
      return product(
        view.monopolies.map((card) => card.id),
        hand,
      );
    case "claim-monopoly":
      return [
        ...one(view.monopolies.map((c) => c.id)),
        ...product(
          view.monopolies.map((c) => c.id),
          ["activate"],
        ),
      ];
    case "activate-monopoly":
      return [...one(hand), ...product(hand, seats)];
    case "interrupt":
      return one((view.interrupts ?? []).map((c) => c.id));
    case "exception":
      return one(
        view.response?.step === "Interrupt" ? ["spend", ...hand] : nodes,
      );
    case "casualties":
      return fixedSizeChoices(
        view.lossChoices ?? [],
        prefix,
        view.lossCount ?? 0,
      );
    case "storage-order":
    case "effect-order":
      return one(seats);
    case "gnu-order":
      return one(["restore", "copyleft", "repo"]);
    case "watchdog":
    case "aggressive":
      return [
        ...one(["return", ...hand]),
        ...(command === "aggressive"
          ? product(["return", ...hand], effects)
          : []),
      ];
    case "copyleft":
      return one(["reveal", ...hand]);
    case "discard":
    case "commit":
    case "train":
    case "admin":
    case "gift":
    case "restore":
    case "virus-score":
    case "store":
      return one(hand);
    case "init-order":
    case "pre-roll":
    case "follow-up":
      return one(view.effectChoices ?? effects);
    case "effects":
      return [
        ...(prefix.length ? [prefix] : []),
        ...(unchosen(view.effectChoices ?? effects, prefix) ?? []).map(
          (effect) => [...prefix, effect],
        ),
      ];
    case "effect-cards":
      return [...new Set([...cards, ...publicCards])].flatMap((id) =>
        sizes([...new Set([...hand, ...publicCards])], 0, 3).map((payment) => [
          id,
          ...payment,
        ]),
      );
    case "licenses":
    case "roll-out": {
      const type =
        command === "roll-out" ? "Deployment Server" : "License Generator";
      const sites = view.nodes.flatMap((node) =>
        node.slots
          .filter((slot) => slot?.name === type && slot.owner === view.seat)
          .map(() => node.id),
      );
      return sizes(sites, command === "roll-out" ? 0 : 1, sites.length);
    }
    case "raid":
      return [
        ...one(nodes),
        ...possibilities,
        ...possibilities.map((row) => [...row, "battle"]),
      ];
    case "hop":
      return one([...nodes, ...view.regions.map((r) => r.id)]);
    case "place-landmark":
    case "cold-start":
    case "recruit":
    case "organize":
    case "convert":
    case "restore-next":
      return one(nodes);
    case "worm-move":
      return one([...nodes, ...view.regions.map((region) => region.id)]);
    case "replace":
      return product(nodes, ["1", "2", "3"]);
    case "network-hub":
      return [
        ...one(hand),
        ...product(
          hand,
          seats.filter((seat) => Number(seat) !== view.seat),
        ),
      ];
    case "peering-hub":
    case "issue":
    case "infect":
    case "replicate":
      return product(hand, nodes);
    case "black-market":
      return choose(hand, 2);
    case "terminate":
      return [[], ...one(damage)];
    case "repair":
      return one(modules);
    case "salvage":
      return one(view.discard.map((card) => card.id));
    case "subroutine":
    case "improvise":
    case "con": {
      const market = (view.worms?.[view.seat - 1]?.market ?? []).map((_, i) =>
        String(i + 1),
      );
      if (command === "improvise")
        return product(market, ["score", "draw"], modules, ["1", "2"]);
      if (command === "con")
        return product(market, ["score", "draw"], modules, modules);
      return product(market, ["score", "draw"]);
    }
    case "jump":
      return one(nodes);
    case "instigate":
      return product(seats, seats);
    case "duel":
      return product(
        seats.filter((seat) => Number(seat) !== view.seat),
        modules,
      );
    case "coerce":
      return product(
        hand,
        view.moduleMarket.map((_, i) => String(i + 1)),
      );
    case "worm-battle":
      return one(["yes", "no"]);
    case "host":
      return one(["pass", ...(view.hostOptions ?? []).map(({ id }) => id)]);
    case "worm-damage":
      return choose(modules, view.worms?.[view.seat - 1]?.damage ?? 1);
    case "trim-worm":
      return choose(modules, view.worms?.[view.seat - 1]?.trim ?? 1);
    case "refresh":
      return sizes(modules, 1, modules.length);
    case "hideout":
      return sizes(modules, 0, modules.length);
    case "aid": {
      const payment =
        view.wormProfile === "jailor" ? [...modules, "coerce"] : modules;
      return [
        ...product(payment, hand),
        ...product(payment, hand, view.wormTakeModules ?? []),
      ];
    }
    case "trim-repo":
      return sizes(repo, 1, repo.length);
    case "clean-install":
    case "distribute":
      return nodes.flatMap((node) =>
        sizes(
          repo,
          command === "clean-install" ? 2 : 1,
          command === "clean-install" ? 2 : 3,
        ).map((payment) => [node, ...payment]),
      );
    case "orchestrate":
      return product(hand, nodes, seats);
    case "hijack":
      return product(effects, hand, nodes);
    case "batch":
      return [...possibilities, ...product(["worm"], nodes)];
    case "pipeline":
      return effects.flatMap((id) =>
        [...possibilities, ...product(["worm"], nodes)].map((row) => [
          id,
          ...row,
        ]),
      );
    case "use":
      return cards.flatMap((id) => [
        [id],
        ...nodes.map((site) => [id, site]),
        ...possibilities.map((move) => [id, ...move]),
      ]);
    case "worker":
    case "link-module": {
      const payments = command === "worker" ? hand : (view.moduleChoices ?? []);
      const variants = [
        ...possibilities.map((route) => ["move", ...route]),
        ...nodes.map((node) => ["battle", node]),
      ];
      return product(effects, payments)
        .filter((row) =>
          prefix.slice(0, 2).every((value, i) => value === row[i]),
        )
        .flatMap((row) => variants.map((variant) => [...row, ...variant]));
    }
    default:
      return expansionRows(command, view, prefix, context, (path) =>
        compileRows(view, context, path),
      );
  }
}

function choiceField(view: ChoiceView, command: string, prefix: string[]) {
  const index = prefix.length;
  if (command === "setup-aws" && index > 0) return "Extra process clearing";
  if (
    command === "job" &&
    view.ibm?.next?.toLowerCase() === "battle" &&
    index === 2
  )
    return "Defender";
  if (command === "compile" && index > 0) {
    const trade = prefix.indexOf("trade");
    if (trade !== -1)
      return index === trade + 1 ? "Card payment" : "Effect card";
    return index === 1 || prefix.at(-1) === "at"
      ? "Clearing"
      : "Payment clearing";
  }
  return (
    expansionField(command, prefix) ??
    steps[command]?.[index] ??
    "Next choice"
  );
}

function label(view: ChoiceView, command: string, prefix: string[], value: string): ChoiceOption {
  const cards = [
    ...view.hand,
    ...(view.att?.hand ?? []),
    ...(view.crowdstrike?.review ?? []),
    ...(view.sources ?? []),
    ...view.monopolies,
    ...view.discard,
    ...view.players.flatMap((player) => player.effects),
  ];
  if (command === "draft") {
    const card = view.draft?.find(
      (item) => factionId.get(item.faction) === value,
    );
    if (card)
      return {
        value,
        label: [card.faction, card.profile, ...(card.cells ?? [])]
          .filter(Boolean)
          .join(" · "),
      };
  }
  if (command === "copyleft" && value === "reveal")
    return { value, label: "Reveal hand to GNU" };
  const field = choiceField(view, command, prefix);
  const card =
    field.toLowerCase().includes("card") ||
    ["effect-cards", "use", "effects"].includes(command)
      ? cards.find((card) => String(card.id) === value)
      : undefined;
  if (card)
    return {
      value,
      label: `${card.name} · ${card.suit}`,
      suit: card.suit,
      card: card.id,
    };
  if (command === "submit" && field === "Job column")
    return { value, label: value[0].toUpperCase() + value.slice(1) };
  const worm = view.worms?.[view.seat - 1];
  if (field === "Worm profile") {
    const profile = view.wormCatalog?.find(({ name }) => name === value);
    if (profile)
      return {
        value,
        label: value[0].toUpperCase() + value.slice(1),
        modules: profile.modules,
      };
  }
  if (field === "Subroutine") {
    const card = worm?.market[Number(value) - 1];
    if (card)
      return {
        value,
        label: card.name + " · " + card.cost.join(" + "),
        suit: card.suit,
      };
  }
  if (
    field === "Inventory module" ||
    (["buy-att"].includes(command) && field === "Module payment")
  ) {
    const part = worm?.modules[Number(value) - 1];
    if (part) {
      const condition = part.damaged
        ? " · Damaged"
        : part.ready
          ? ""
          : " · Exhausted";
      return { value, moduleSlot: Number(value), label: value + ". " + part.name + condition };
    }
    if (value === "coerce") return { value, label: "Coerced module" };
  }
  if (field === "Host module")
    return {
      value,
      label:
        view.hostOptions?.find(({ id }) => String(id) === value)?.name ??
        "Leave host module",
    };
  if (field === "Use ability")
    return {
      value,
      label: value === "yes" ? "Use " + view.response?.step : "Pass",
    };
  if (field === "Module type" && command === "coerce")
    return {
      value,
      label: view.moduleMarket[Number(value) - 1]?.name ?? value,
    };
  if (field === "Attacker")
    return { value, label: view.players[Number(value) - 1]?.faction ?? value };
  if (field === "Defender")
    return {
      value,
      label: view.players[Number(value) - 1]?.faction ?? value,
      anchor:
        command === "network-hub"
          ? view.nodes.find((node) => node.landmarks.includes("Network Hub"))
              ?.id
          : ["duel", "instigate"].includes(command)
            ? worm?.pawn
            : command === "bears" && prefix[0] === "battle"
              ? view.bears?.cells[view.bears.active - 1]?.site
              : command === "spacex" && prefix[0] === "finish"
                ? view.spacex?.deployment
                : view.nodes.some(({ id }) => id === prefix.at(-1))
                  ? prefix.at(-1)
                  : undefined,
    };
  if (command === "replace" && field === "Service slot")
    return { value, label: "Slot " + value, anchor: prefix[0] };
  const pieceSite =
    command === "casualties"
      ? view.response?.node
      : command === "terminate"
        ? view.players[view.seat - 1]?.pawn
        : null;
  if (pieceSite)
    return {
      value,
      label: value.replace(/^slot(\d+)$/, "Slot $1"),
      anchor: pieceSite,
    };
  if (field === "Job") {
    const job = view.ibm?.jobs.find(
      (j) => j.index === Number(value) && j.column === view.ibm?.next,
    );
    return {
      value,
      label: `${job?.column ?? "Job"} ${value}${job ? " · " + job.suit : ""}`,
    };
  }
  const node =
    (command === "setup-microsoft" ||
      /clearing|origin|destination|license from|corner/i.test(field)) &&
    view.nodes.find((n) => n.id === value);
  const region =
    /region/i.test(field) && view.regions.find((r) => r.id === value);
  return {
    value,
    label: node
      ? `${value} · ${node.suit}`
      : region
        ? `${value} · Off-grid`
        : (expansionLabel(view, command, field, value) ?? value),
    ...(node
      ? { site: value, suit: node.suit }
      : region
        ? { site: value }
        : {}),
  };
}

export function actionText(command: string, args: string[]) {
  if (command === "network-hub" && args.length === 2)
    return ["target", args[1], command, args[0]].join(" ");
  if (command === "job" && args.length === 3)
    return ["target", args[2], "job", args[0], args[1]].join(" ");
  return [command, ...args].join(" ");
}

export function legalChoices(view: ChoiceView, command: string, prefix: string[], probe: ChoiceProbe) {
  if (!actionNames(view).includes(command))
    return { revision: view.revision, complete: false, options: [] };
  const blocked = new Set();
  if (command === "job") {
    // A bare job is accepted only when there is no way to execute it.
    // The engine then performs SYSTEM ABEND regardless of a supplied target.
    const jobs = (view.ibm?.jobs ?? []).filter(
      (job) => !job.done && job.column === view.ibm?.next,
    );
    const accepted = probe(jobs.map((job) => "job " + job.index));
    jobs.forEach((job, i) => {
      if (accepted[i] === "1") blocked.add(String(job.index));
    });
  }
  const choices: string[][] = [];
  const unique = new Set();
  for (const args of candidates(command, view, prefix)) {
    if (blocked.has(args[0]) && args.length > 1) continue;
    if (!prefix.every((value, index) => args[index] === value)) continue;
    const line = actionText(command, args);
    if (!unique.has(line)) {
      unique.add(line);
      choices.push(args);
    }
  }
  const options = new Map<string, ChoiceOption>();
  let complete = false;
  // Only one legal witness per next choice is needed.
  const groups = Map.groupBy(choices, (args) => args[prefix.length]);
  for (const [value, optionsForValue] of groups) {
    for (let offset = 0; offset < optionsForValue.length; offset += 64) {
      const batch = optionsForValue
        .slice(offset, offset + 64)
        .map((args) => actionText(command, args));
      if (!probe(batch).includes("1")) continue;
      if (value === undefined) complete = true;
      else {
        const option = label(view, command, prefix, value);
        if (!prefix.length && blocked.has(value)) {
          option.label += " · Triggers SYSTEM ABEND";
          option.abend = true;
        }
        options.set(value, option);
      }
      break;
    }
  }
  return {
    revision: view.revision,
    complete,
    options: [...options.values()],
    label: choiceField(view, command, prefix),
  };
}

function hasLegalAction(command: string, view: ChoiceView, probe: ChoiceProbe, prefix: string[] = []) {
  let batch: string[] = [];
  for (const args of candidates(command, view, prefix)) {
    batch.push(actionText(command, args));
    if (batch.length !== 32) continue;
    if (probe(batch).includes("1")) return true;
    batch = [];
  }
  return batch.length > 0 && probe(batch).includes("1");
}

export function legalActions(view: ChoiceView, probe: ChoiceProbe) {
  return actionNames(view).filter((command) => hasLegalAction(command, view, probe));
}

export function actionMenu(view: ChoiceView, probe: ChoiceProbe) {
  let spaceXOperations: { value: string; legal: boolean }[] = [];
  const actions = actionNames(view).filter((command) => {
    if (command !== "spacex") return hasLegalAction(command, view, probe);
    spaceXOperations = Array.from(offeredVerbs(view, command), (value) => ({
      value,
      legal: hasLegalAction(command, view, probe, [value]),
    }));
    return spaceXOperations.some(({ legal }) => legal);
  });
  return { revision: view.revision, actions, spaceXOperations };
}
