import type { ChoiceCard, ChoiceDomain, ChoiceNode, ChoiceView } from "./choice-view.mts";

const array = (count: number, from = 1) =>
  Array.from({ length: Math.max(0, count) }, (_, i) => String(i + from));
const suits = ["Compute", "Storage", "Network"];
const prices = ["1", "2", "3", "4"];
const payloadNames: Record<string, string> = {
  ddos: "DDoS",
  lockout: "Lockout",
  blackmail: "Blackmail",
  phishing: "Phishing",
};
const payloads = Object.keys(payloadNames);
const operations = [
  "dash",
  "assault",
  "skirmish",
  "escape",
  "mobilize",
  "cache",
  "bootstrap",
];
const columns = ["move", "extract", "curate"];
const moduleIds = array(8);
const compilers = ["data", "billing"];

function* product(...domains: (string | number)[][]): Generator<string[]> {
  if (!domains.length) {
    yield [];
    return;
  }
  const [first, ...rest] = domains;
  for (const item of first)
    for (const tail of product(...rest)) yield [String(item), ...tail];
}

function* subsets(values: string[], min = 0, max = values.length, chosen: string[] = []): Generator<string[]> {
  if (chosen.length >= min) yield chosen;
  if (chosen.length >= max) return;
  for (let index = 0; index < values.length; index++) {
    const value = values[index];
    if (index && value === values[index - 1]) continue;
    yield* subsets(values.slice(index + 1), min, max, [...chosen, value]);
  }
}

function* withDefender(nodes: string[], rivals: string[]) {
  yield* product(nodes);
  yield* product(nodes, rivals);
}

function unchosen(items: string[], prefix: string[]) {
  const unused = [...items];
  for (const value of prefix) {
    const index = unused.indexOf(value);
    if (index < 0) return [];
    unused.splice(index, 1);
  }
  return unused;
}

function* payments(values: string[], minimum: number, maximum: number, prefix: string[]) {
  const unused = unchosen(values, prefix);
  if (unused.length + prefix.length !== values.length) return;
  yield* subsets(unused, minimum, maximum, prefix);
}

export function offeredVerbs(view: Pick<ChoiceView, "commands">, family: string) {
  const prefix = new RegExp(`\\b${family} ([a-z-]+(?:\\|[a-z-]+)*)`, "g");
  return new Set(
    [...view.commands.matchAll(prefix)].flatMap((entry) => entry[1].split("|")),
  );
}

export function* expansionRows(command: string, view: ChoiceView, prefix: string[], domain: ChoiceDomain, compile: (prefix: string[]) => string[][]): Generator<string[]> {
  const { nodes, seats, hand, possibilities } = domain;
  const { aws, att, botnet, swarm, scale, spacex, crowdstrike, bears } = view;
  const rivals = seats.filter((seat) => Number(seat) !== view.seat);
  const regions = view.regions.map(({ id }) => id);
  const owned = (site: ChoiceNode | undefined, seat: number | string = view.seat) => site?.processes[Number(seat) - 1] ?? 0;
  const has = (node: ChoiceNode, name: string) => node.tokens?.some((token) => token.name === name);
  const sitesWith = (name: string) =>
    view.nodes.filter((node) => has(node, name)).map(({ id }) => id);
  const present = (node: string, seat: number | string = view.seat) =>
    owned(
      view.nodes.find((site) => site.id === node),
      seat,
    );
  const ids = (cards: ChoiceCard[]) => cards.map(({ id }) => String(id));
  const choices = offeredVerbs(view, command);
  if (
    command === "crowd" &&
    crowdstrike?.reserves &&
    view.players[view.seat - 1].faction === "CrowdStrike" &&
    !view.response
  )
    choices.add("release-reserves");
  const selectedVerb = (verb: string) =>
    (!prefix.length || prefix[0] === verb) && choices.has(verb);
  const withVerb = function* (verb: string, rows: Iterable<string[]>) {
    if (selectedVerb(verb)) for (const row of rows) yield [verb, ...row];
  };
  const transfers = function* () {
    if (!aws) return;
    for (const node of sitesWith("Gateway")) {
      yield* product([node], array(present(node)), ["in"]);
      yield* product([node], array(aws.cloud), ["out"]);
    }
  };
  const awsBuild = () => product(hand, nodes, compilers);
  switch (command) {
    case "aws-recruit":
    case "constellation":
    case "deck-draw":
      yield [];
      return;
    case "aws-build":
      yield* awsBuild();
      return;
    case "aws-transfer":
      yield* transfers();
      return;
    case "aws-connect":
      yield* product(hand, nodes, array(Math.min(aws?.cloud ?? 0, 4), 0));
      yield* product(
        hand,
        nodes,
        array(Math.min(aws?.cloud ?? 0, 4), 0),
        sitesWith("Gateway"),
      );
      return;
    case "aws-outage":
      yield* product(aws?.outage ?? []);
      return;
    case "aws-enable":
      if (!aws) return;
      for (const service of aws.catalog) {
        if (
          service.enabled ||
          !aws.quotas[service.tier - 1] ||
          (prefix.length && prefix[0] !== String(service.id))
        )
          continue;
        for (const cards of payments(
          hand,
          service.reveals,
          service.reveals,
          prefix.slice(1),
        ))
          yield [String(service.id), ...cards];
      }
      return;
    case "aws-service": {
      if (!aws) return;
      function* serviceRows(id: number, followUp = false, paid: string[] = []) {
        if (id === 1 && !followUp) {
          for (const [card, node, type] of awsBuild())
            yield ["build", node, card, type];
        }
        if (id === 2 || id === 4) {
          for (const battle of withDefender(nodes, rivals))
            yield ["battle", ...battle];
        }
        if (id === 3 || id === 4) {
          for (const move of possibilities) yield ["move", ...move];
          for (const transfer of transfers()) yield ["transfer", ...transfer];
        }
        if (id === 5 && !followUp) {
          for (const cards of payments(hand, 1, hand.length, paid))
            yield ["spend", ...cards];
        }
        if (id >= 7 && !followUp) yield [];
      }
      for (const { id, enabled, used } of aws.catalog) {
        const service = String(id);
        if (!enabled || (prefix.length && prefix[0] !== service)) continue;
        if (!used && id !== 6)
          for (const row of serviceRows(id, false, prefix.slice(2)))
            yield [service, ...row];
        if (!used && id === 6)
          for (const copy of aws.catalog) {
            if (
              !copy.enabled ||
              copy.id === 6 ||
              (prefix.length > 1 && prefix[1] !== String(copy.id))
            )
              continue;
            for (const row of serviceRows(copy.id, false, prefix.slice(3)))
              yield [service, String(copy.id), ...row];
          }
        if (aws.followUp?.service === id)
          for (const row of serviceRows(4, true))
            yield [...(id === 6 ? [service, "4"] : [service]), "again", ...row];
      }
      return;
    }
    case "buy-att": {
      if (!att?.purchases) return;
      const worm = view.players[view.seat - 1].faction.startsWith("Worm");
      const parts = array(view.wormModules ?? 0);
      if (view.players[view.seat - 1].profile === "jailor")
        parts.push("coerce");
      for (const [index, service] of ["data", "transit", "lease"].entries()) {
        if (
          (worm && service === "lease") ||
          (prefix.length && prefix[0] !== service)
        )
          continue;
        const cards = service === "data" ? ids(att.hand) : [null];
        for (const card of cards) {
          if (card && prefix.length >= 2 && prefix[1] !== card) continue;
          const args = card ? [service, card] : [service];
          if (!worm) {
            yield args;
            continue;
          }
          for (const list of payments(
            parts,
            att.prices[index],
            att.prices[index],
            prefix.slice(args.length),
          ))
            yield [...args, ...list];
        }
      }
      return;
    }
    case "att": {
      if (!att) return;
      const credits = seats.filter(
        (seat) =>
          att.balance[Number(seat) - 1] - att.committed[Number(seat) - 1] > 0,
      );
      yield* withVerb("prices", product(prices, prices, prices));
      yield* withVerb("exchange", product(nodes));
      yield* withVerb("draw", product(credits));
      yield* withVerb("recruit", product(credits, nodes));
      if (selectedVerb("battle"))
        for (const credit of credits)
          for (const battle of withDefender(
            nodes.filter((node) => present(node, credit)),
            seats.filter((seat) => seat !== credit),
          ))
            yield ["battle", credit, ...battle];
      if (selectedVerb("move"))
        for (const owner of credits)
          for (const site of nodes)
            if (present(site, owner))
              for (const move of product(
                [site],
                nodes.filter((dest) => dest !== site),
                array(present(site, owner)),
              ))
                yield ["move", owner, ...move];
      for (const verb of ["compile", "sell"]) {
        if (!selectedVerb(verb)) continue;
        const slots = credits.flatMap((seat) =>
          suits.map((suit) => seat + ":" + suit.toLowerCase()),
        );
        for (const card of view.hand) {
          const id = String(card.id);
          if (card.interrupt || (prefix.length > 1 && prefix[1] !== id))
            continue;
          const cost = card.cost ?? card.icons ?? 0;
          const domains = Array.from({ length: cost }, (_, i) =>
            prefix[2 + i]
              ? slots.filter((slot) => slot === prefix[2 + i])
              : slots,
          );
          for (const row of product(...domains)) {
            const args = [verb, id, ...row];
            if (verb === "compile" && card.name === "Process Fork")
              for (const node of nodes) yield [...args, "at", node];
            else if (verb === "compile" && card.name === "Package Theft")
              for (const [gift, take] of product(
                hand,
                view.players.flatMap((p) => ids(p.effects)),
              ))
                yield [...args, "trade", gift, take];
            else yield args;
          }
        }
      }
      return;
    }
    case "botnet": {
      if (!botnet) return;
      const tokens = view.nodes
        .filter((node) =>
          node.tokens?.some((token) => token.faction === "Botnet"),
        )
        .map(({ id }) => id);
      yield* withVerb("flip", product(tokens));
      yield* withVerb("plant", product(nodes, payloads));
      yield* withVerb("swap", product(tokens, tokens));
      yield* withVerb("overtime", [[]]);
      if (selectedVerb("recruit"))
        for (const card of view.hand) {
          const id = String(card.id);
          if (prefix.length > 1 && prefix[1] !== id) continue;
          for (const suit of card.suit === "Root" ? suits : [card.suit]) {
            const args =
              card.suit === "Root" ? ["recruit", id, suit] : ["recruit", id];
            const sites = view.nodes
              .filter(
                (node) =>
                  node.suit === suit ||
                  node.suit === "Root" ||
                  node.suits?.includes(suit),
              )
              .map(({ id }) => id);
            for (const row of payments(
              sites,
              0,
              sites.length,
              prefix.slice(args.length),
            ))
              yield [...args, ...row];
          }
        }
      return;
    }
    case "probe": {
      const hidden = sitesWith("Face-down Payload");
      yield* product(hidden, payloads, hand);
      return;
    }
    case "swarm": {
      if (!swarm) return;
      yield* withVerb("objective", product(array(8)));
      yield* withVerb("grow", product(swarm.growth));
      yield* withVerb("failover", product(nodes));
      yield* withVerb(
        "advance",
        nodes.flatMap((node) =>
          array(
            (swarm.orchestrator ? present(swarm.orchestrator) : 0) + 1,
            0,
          ).map((count) => [node, count]),
        ),
      );
      yield* withVerb("build", product(hand, nodes));
      yield* withVerb("overload", product(hand, nodes));
      yield* withVerb("battle", withDefender(nodes, rivals));
      yield* withVerb("loot", withDefender(nodes, rivals));
      yield* withVerb("roll", [[]]);
      yield* withVerb("next", [[]]);
      yield* withVerb(
        "fault",
        payments(sitesWith("Overload"), 0, 3, prefix.slice(1)),
      );
      yield* withVerb("take", product(moduleIds));
      yield* withVerb("allocate", payments(moduleIds, 1, 3, prefix.slice(1)));
      yield* withVerb("replace", [
        ...product(["command", "capacity"]),
        ...product(["command", "capacity"], array(4)),
      ]);
      if (selectedVerb("compile"))
        for (const mode of ["keep", "score"])
          if (prefix.length <= 1 || prefix[1] === mode)
            for (const row of compile(prefix.slice(2)))
              yield ["compile", mode, ...row];
      return;
    }
    case "scale": {
      if (!scale) return;
      const tasks = array(scale.workflow[scale.column ?? 0].length);
      const samplesAt = (node: string) =>
        scale.samples
          .filter((sample) => sample.site === node)
          .map((sample) => String(sample.id));
      const nearSamples = (node: string) =>
        scale.samples
          .filter((sample) =>
            view.regions.some(
              ({ id, adjacent }) =>
                sample.site === id && adjacent.includes(node),
            ),
          )
          .map((sample) => String(sample.id));
      yield* withVerb("deploy", product(nodes, array(3), ["front", "back"]));
      yield* withVerb("pack", product(array(3)));
      yield* withVerb("recruit", product(nodes, hand));
      yield* withVerb("bounty", product(regions));
      if (selectedVerb("move"))
        for (const task of tasks)
          for (const move of possibilities) {
            const head = ["move", task, ...move];
            if (
              !prefix.slice(0, head.length).every((arg, i) => arg === head[i])
            )
              continue;
            for (const list of payments(
              samplesAt(move[0]),
              0,
              Number(move[2]),
              prefix.slice(head.length),
            ))
              yield [...head, ...list];
          }
      if (selectedVerb("extract"))
        for (const [task, node] of product(tasks, nodes)) {
          yield ["extract", task, node];
          for (const sample of ["-", ...nearSamples(node)]) {
            yield ["extract", task, node, sample];
            for (const rival of rivals)
              yield ["extract", task, node, sample, rival];
          }
        }
      if (selectedVerb("curate"))
        for (const [task, node] of product(tasks, nodes)) {
          const head = ["curate", task, node];
          if (!prefix.slice(0, 3).every((arg, i) => arg === head[i])) continue;
          for (const list of payments(
            samplesAt(node),
            1,
            samplesAt(node).length,
            prefix.slice(3),
          ))
            yield [...head, ...list];
        }
      if (selectedVerb("schedule")) {
        const selected = prefix.slice(1);
        const chosen = selected.filter((_, i) => i % 2 === 0);
        if (selected.length && selected.length % 2 === 0)
          yield ["schedule", ...selected];
        for (const card of selected.length % 2
          ? [selected[selected.length - 1]]
          : hand.filter((id) => !chosen.includes(id)))
          for (const column of columns)
            yield [
              "schedule",
              ...selected.slice(0, selected.length - (selected.length % 2)),
              card,
              column,
            ];
      }
      if (selectedVerb("shift"))
        for (const [index, from] of columns.entries())
          for (const row of product(
            [from],
            array(scale.workflow[index].length),
            columns,
          ))
            yield ["shift", ...row];
      return;
    }
    case "spacex": {
      if (!spacex) return;
      yield* withVerb("reinforce", [[]]);
      yield* withVerb(
        "reconnect",
        payments(sitesWith("StarShield"), 0, nodes.length, prefix.slice(1)),
      );
      yield* withVerb("deploy", product(nodes));
      yield* withVerb("escalate", product(nodes));
      yield* withVerb(
        "move",
        nodes.flatMap((node) =>
          array(present(node)).map((count) => [node, count]),
        ),
      );
      yield* withVerb("finish", [
        ["pass"],
        ["station"],
        ["battle"],
        ...product(["battle"], rivals),
      ]);
      yield* withVerb("retaliate", withDefender(spacex.retaliation, rivals));
      yield* withVerb("uplink", [...product(hand), ...product(hand, suits)]);
      return;
    }
    case "open-access":
      yield* product(sitesWith("StarShield"));
      yield* product(sitesWith("StarShield"), hand);
      return;
    case "spectrum":
      yield* product(suits);
      return;
    case "onboard":
      yield* compile(prefix);
      return;
    case "crowd": {
      if (!crowdstrike) return;
      if (selectedVerb("move"))
        for (const card of hand)
          for (const move of possibilities) yield ["move", card, ...move];
      yield* withVerb("recruit", product(hand, nodes));
      yield* withVerb(
        "install",
        product(hand, nodes, array(crowdstrike.reserves + 1, 0)),
      );
      if (selectedVerb("battle"))
        for (const card of hand)
          for (const battle of withDefender(nodes, rivals))
            yield ["battle", card, ...battle];
      yield* withVerb(
        "secure",
        payments(
          [
            ...sitesWith("Detection Endpoint"),
            ...sitesWith("Prevention Endpoint"),
          ],
          0,
          nodes.length,
          prefix.slice(1),
        ),
      );
      yield* withVerb(
        "respond",
        product(["pass", "store", ...array(crowdstrike.reserves + 4)]),
      );
      yield* withVerb("release-reserves", product(array(crowdstrike.reserves)));
      if (selectedVerb("review"))
        for (const card of ids(crowdstrike.review)) {
          yield ["review", card, "return"];
          for (const node of nodes) {
            yield ["review", card, "enforce", node];
            for (const reward of ["reserve", "score"])
              yield ["review", card, "release", node, reward];
            for (const destination of nodes.filter((site) => site !== node)) {
              yield ["review", card, "evict", node, destination];
              for (const rival of rivals)
                yield ["review", card, "evict", node, destination, rival];
            }
          }
        }
      return;
    }
    case "support-losses": {
      const support = view.defenseSupport;
      if (!support) return;
      for (const count of array(support.crowdstrike + 1, 0))
        if (
          support.hits - Number(count) >= 0 &&
          support.hits - Number(count) <= support.orbital
        )
          yield [count, String(support.hits - Number(count))];
      return;
    }
    case "bears": {
      if (!bears) return;
      const cells = array(bears.cells.length);
      const active = bears.cells[bears.active - 1];
      const count = active?.site && regions.includes(active.site)
        ? bears.operators[regions.indexOf(active.site)]
        : active?.site
          ? present(active.site)
          : 0;
      yield* withVerb("ready", [...product(cells), ...product(cells, regions)]);
      yield* withVerb(
        "move",
        product([...nodes, ...regions], array(count + 1, 0)),
      );
      yield* withVerb("battle", [
        [],
        ...product(rivals),
        ...product(["-", ...rivals], regions),
      ]);
      yield* withVerb("take", product(rivals, moduleIds));
      yield* withVerb("finish", [[]]);
      yield* withVerb("recruit", product(nodes, hand));
      yield* withVerb("release", product([...nodes, "pass"]));
      yield* withVerb("release-seat", product(rivals));
      yield* withVerb("capture", product(bears.capture));
      yield* withVerb("disperse", product(bears.disperse));
      yield* withVerb("ability", product(["use", "pass"]));
      if (selectedVerb("compile"))
        for (const row of compile(prefix.slice(1))) yield ["compile", ...row];
      if (selectedVerb("op"))
        for (const type of operations) {
          if (prefix.length > 1 && prefix[1] !== type) continue;
          for (const row of payments(
            array(bears.arsenal.length),
            1,
            3,
            prefix.slice(2),
          ))
            yield ["op", type, ...row];
        }
      return;
    }
  }
}

const fields: Record<string, string[] | Record<string, string[]>> = {
  "aws-build": ["Card payment", "Clearing", "Center type"],
  "aws-transfer": ["Gateway clearing", "Processes", "Direction"],
  "aws-connect": [
    "Card payment",
    "Clearing",
    "Processes",
    "Gateway clearing to replace",
  ],
  "aws-enable": ["Managed service", "Card to reveal"],
  "aws-outage": ["Managed service"],
  "buy-att": ["Service"],
  "open-access": ["Clearing", "Card payment"],
  "support-losses": ["CrowdStrike losses", "Orbital losses"],
  probe: ["Clearing", "Payload type", "Card payment"],
  att: {
    prices: ["Data price", "Transit price", "Lease price"],
    draw: ["Credit owner"],
    exchange: ["Clearing"],
    battle: ["Credit owner", "Clearing", "Defender"],
    move: ["Credit owner", "Origin", "Destination", "Processes"],
    recruit: ["Credit owner", "Clearing"],
    compile: ["Card to compile", "Credit and suit"],
    sell: ["Card to sell", "Credit and suit"],
  },
  botnet: {
    flip: ["Clearing"],
    plant: ["Clearing", "Payload type"],
    swap: ["First clearing", "Second clearing"],
    recruit: ["Card payment", "Suit or clearing", "Clearing"],
  },
  swarm: {
    objective: ["Objective"],
    grow: ["Clearing"],
    failover: ["Clearing"],
    build: ["Card payment", "Clearing"],
    overload: ["Card payment", "Clearing"],
    advance: ["Destination", "Processes"],
    battle: ["Clearing", "Defender"],
    loot: ["Clearing", "Defender"],
    fault: ["Clearing"],
    compile: ["Reward", "Card to compile", "Payment clearing"],
    take: ["Module type"],
    allocate: ["Module type"],
    replace: ["Rack track", "Rack space"],
  },
  scale: {
    deploy: ["Clearing", "Center", "Side"],
    pack: ["Center"],
    recruit: ["Clearing", "Card payment"],
    bounty: ["Off-grid region"],
    move: [
      "Workflow task",
      "Origin",
      "Destination",
      "Processes",
      "Data Sample",
    ],
    extract: ["Workflow task", "Clearing", "Data Sample", "Defender"],
    curate: ["Workflow task", "Clearing", "Data Sample"],
    shift: ["From column", "Workflow task", "To column"],
    schedule: ["Card to schedule", "Workflow column"],
  },
  spacex: {
    reconnect: ["Clearing"],
    deploy: ["Destination"],
    escalate: ["Clearing"],
    move: ["Origin", "Processes"],
    finish: ["Deployment outcome", "Defender"],
    retaliate: ["Clearing", "Defender"],
    uplink: ["Card payment", "Suit"],
  },
  crowd: {
    move: ["Card payment", "Origin", "Destination", "Processes"],
    recruit: ["Card payment", "Clearing"],
    install: ["Card payment", "Clearing", "Reserves to deploy"],
    battle: ["Card payment", "Clearing", "Defender"],
    review: [
      "Revealed card",
      "Review action",
      "Clearing",
      "Review choice",
      "Defender",
    ],
    secure: ["Endpoint clearing"],
    respond: ["Exception response"],
    "release-reserves": ["Processes"],
  },
  bears: {
    ready: ["Cell", "Off-grid region"],
    move: ["Clearing or off-grid region", "Operators"],
    battle: ["Defender", "Escape region"],
    take: ["Owner", "Module type"],
    op: ["Operation", "Arsenal module"],
    recruit: ["Clearing", "Card payment"],
    release: ["Clearing"],
    "release-seat": ["Player"],
    capture: ["Off-grid region"],
    disperse: ["Off-grid region"],
    ability: ["Cell ability"],
    compile: ["Card to compile", "Payment clearing"],
  },
};

export function expansionField(command: string, prefix: string[]) {
  const spec = fields[command];
  if (command === "buy-att" && prefix.length)
    return prefix[0] === "data" && prefix.length === 1
      ? "Public Data card"
      : "Module payment";
  if (command === "aws-service") {
    if (!prefix.length) return "Managed service";
    const copy = prefix[0] === "6";
    if (copy && prefix.length === 1) return "Copy managed service";
    const index = copy ? 2 : 1;
    const again = prefix[index] === "again" ? 1 : 0;
    const operation = prefix[index + again];
    if (!operation) return "Service action";
    const part = prefix.length - index - again - 1;
    return (
      ({
        move: ["Origin", "Destination", "Processes"],
        transfer: ["Gateway clearing", "Processes", "Direction"],
        battle: ["Clearing", "Defender"],
        build: ["Clearing", "Card payment", "Center type"],
        spend: ["Card payment"],
      } as Record<string, string[]>)[operation]?.[part] ?? "Card payment"
    );
  }
  if (command === "scale" && prefix[0] === "schedule")
    return prefix.length % 2 ? "Card to schedule" : "Workflow column";
  if (
    command === "crowd" &&
    prefix[0] === "review" &&
    prefix.length === 4 &&
    prefix[2] === "evict"
  )
    return "Destination";
  if (!spec) return null;
  if (Array.isArray(spec))
    return spec[Math.min(prefix.length, spec.length - 1)];
  if (!prefix.length) return "Action";
  const args = spec[prefix[0]];
  return args?.[Math.min(prefix.length - 1, args.length - 1)];
}

const objectives = [
  "Fault Tolerance",
  "Reorder",
  "Throughput",
  "Resource Allocation",
  "Chain",
  "Exploration",
  "Hardening",
  "Aggressive Optimization",
];
const title = (name: string) =>
  name[0]?.toUpperCase() + name.slice(1).replaceAll("-", " ");

export function expansionLabel(view: ChoiceView, command: string, field: string, value: string) {
  if (field === "Payload" || field === "Payload type") return payloadNames[value];
  if (field === "Managed service" || field === "Copy managed service")
    return view.aws?.catalog.find(({ id }) => id === Number(value))?.name;
  if (field === "Objective") return objectives[Number(value) - 1];
  if (field === "Credit owner" || field === "Owner" || field === "Player")
    return view.players[Number(value) - 1]?.faction;
  if (field === "Data Sample") {
    if (value === "-") return "No sample";
    const sample = view.scale?.samples.find(({ id }) => id === Number(value));
    return (
      sample &&
      [sample.type, sample.site, sample.value]
        .filter((label) => label != null)
        .join(" · ")
    );
  }
  if (field === "Cell") return view.bears?.cells[Number(value) - 1]?.name;
  if (field === "Arsenal module")
    return view.bears?.arsenal[Number(value) - 1]?.name;
  if (field === "Center") return view.scale?.centers[Number(value) - 1]?.type;
  if (field === "Workflow task")
    return view.scale?.workflow[view.scale.column ?? 0]?.[Number(value) - 1]
      ?.name;
  if (field === "Credit and suit" && value.includes(":")) {
    const [owner, suit] = value.split(":");
    return `${view.players[Number(owner) - 1].faction} · ${title(suit)}`;
  }
  if (field === "Action" && fields[command]) return title(value);
  if (field === "Service" && command === "buy-att") {
    const index = ["data", "transit", "lease"].indexOf(value);
    if (index >= 0 && view.att) return `${title(value)} · Cost ${view.att.prices[index]}`;
  }
  if (field === "Module type")
    return view.moduleMarket?.[Number(value) - 1]?.name;
  return null;
}
