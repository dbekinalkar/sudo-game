import { element as h, panel } from "./ui.mjs";
import { factionClass, moduleIcon } from "./assets/icons.mjs";
import { info, turnSheet } from "./turn.mjs";

const moduleLabel = (name, state = "") =>
  h("span", { class: "faction-detail-row" }, moduleIcon(name), name + state);
const managedServiceRules = {
  CloudFormation: "Reveal any card to place a Data Center or Billing Center in any clearing you rule.",
  Security: "Initiate a battle.",
  "Transit Gateway": "Take a move.",
  ECS: "Take up to two moves or initiate up to two battles.",
  "AWS Marketplace": "Spend one or more cards of the same suit. Score one point per card.",
  Lambda: "Take the action of an enabled Tier 1 or Tier 2 Managed Service.",
  "Direct Connect": "Score two points if all three Gateways are on the map.",
  "AWS Billing": "Score one point per Billing Center on the map.",
  EC2: "Score one point per Data Center on the map.",
};
const list = (rows) =>
  h(
    "ul",
    { class: "compact-list" },
    rows.map((row) => h("li", {}, row)),
  );
const cards = (items, empty) =>
  items.length
    ? list(items.map(({ name, suit }) => name + " · " + suit))
    : h("p", {}, empty);
const rack = (name, modules) =>
  h(
    "div",
    {},
    h("strong", {}, name),
    modules.length
      ? list(modules.map((module) => moduleLabel(module)))
      : h("p", {}, "Empty"),
  );

export const expansionHelp = {
  AWS: "Recruit in the Private Cloud, move through Gateways, and use cards to enable managed services.",
  "AT&T":
    "Commit a Credit to act with its owner's processes. Spend Credits and Exchanges to compile or sell.",
  Botnet:
    "Compile from ready Payloads, then flip or recruit through them. Their locations are public. Face-down types stay private.",
  "AI Swarm":
    "Cascade removes enemy infrastructure at Overloads. Choose an Objective, then use Command and Capacity modules to advance.",
  "Scale AI":
    "Deploy Labeling Centers and execute Workflow tasks in column order. Curate samples into Training Sets.",
  SpaceX:
    "StarLink adds Orbital to a clearing. StarShield replaces the printed suit. Orbital discards enter the Constellation.",
  CrowdStrike:
    "Install Detection Endpoints and flip ruled Endpoints to Prevention. Audit enemy infrastructure at Prevention Endpoints.",
  "Dancing Bears":
    "Ready one Cell at a time. Spend Arsenal modules for Operations. Reset after all three Cells retire.",
  "Buy AT&T service":
    "Data buys a public card. Transit lets you use a backbone. Lease lets you act with AT&T processes.",
  "Managed service":
    "Enabled AWS services offer additional actions. Revealing cards enables services and releases the next Quota.",
  "Service outage":
    "Choose a managed service to lose after an enemy removes an AWS center.",
  "Choose defense losses":
    "Choose how many hits are absorbed by CrowdStrike and Orbital support.",
  Bounty: "Return the removed Data Sample to an off-grid region.",
  "Fault Tolerance":
    "Choose which adjacent Overloads to remove to recruit before battle.",
  "Cell ability":
    "Choose whether the active Cell uses its ability in this battle.",
  Probe:
    "Spend a matching card to check the type of a face-down Payload. The result is private to the probing player.",
  "Open access":
    "Flip a StarShield to StarLink. You may owe a card to the player who rules the station.",
};

export const expansionActions = {
  "aws-build": [
    "Build an AWS center",
    "Spend a matching card to build a Data or Billing Center.",
  ],
  "aws-recruit": [
    "Recruit to the cloud",
    "Add one process to the Private Cloud.",
  ],
  "aws-transfer": [
    "Transfer through a Gateway",
    "Move processes between the Private Cloud and a Gateway.",
  ],
  "aws-connect": [
    "Open a Gateway",
    "Spend a matching card to open a Gateway and deploy up to four processes.",
  ],
  "aws-enable": [
    "Enable a managed service",
    "Reveal cards to enable a service within its tier quota.",
  ],
  att: [
    "Carrier operations",
    "Commit Credits to act with their owners’ processes, or open an Exchange.",
  ],
  botnet: [
    "Payload operations",
    "Plant, swap, or flip Payloads and recruit when the current step allows.",
  ],
  swarm: [
    "Swarm operations",
    "Choose Objectives, use the Model Rack, and act with the Orchestrator.",
  ],
  scale: [
    "Workflow operations",
    "Deploy Centers, schedule tasks, or execute the current Workflow column.",
  ],
  spacex: [
    "Orbital operations",
    "Manage ground stations, deploy processes, or use a station’s Orbital effects.",
  ],
  crowd: [
    "CrowdStrike operations",
    "Respond to threats, manage Endpoints and Reserves, and handle Review.",
  ],
  bears: [
    "Cell operations",
    "Ready Cells, spend Arsenal modules, or manage captured Assets.",
  ],
  constellation: [
    "Draw from the Constellation",
    "Prefer the Constellation for your next draw.",
  ],
  "deck-draw": ["Draw from the Deck", "Use the main Deck for your next draw."],
  onboard: [
    "Onboard compilation",
    "Compile a card using the free suits from the Onboard effect.",
  ],
};

const optionHelp = {
  "att/draw": "Commit one Credit to draw a card.",
  "att/exchange":
    "Establish an Exchange at a clearing where AT&T has the required presence.",
  "att/recruit": "Commit a Credit to recruit using its owner's position.",
  "att/move": "Commit a Credit and take a move with its owner’s processes.",
  "att/battle": "Commit a Credit to battle from its owner’s position.",
  "att/compile": "Pay with Credits assigned to the required Exchange suits.",
  "att/sell":
    "Spend Credits against the recipe to sell rather than compile the card.",
  "att/prices":
    "Set the prices for Data, Transit, and Lease for other players.",
  "spacex/reconnect": "Restore service to a station at the selected clearing.",
  "spacex/reinforce":
    "Recruit processes at your StarLink and StarShield stations.",
  "spacex/deploy":
    "Choose the destination for a deployment through connected stations.",
  "spacex/escalate":
    "Upgrade StarLink to StarShield. The clearing’s suit becomes Orbital.",
  "spacex/retaliate": "Battle at a clearing where SpaceX is owed retaliation.",
  "spacex/uplink": "Spend a card to route an Uplink through a station.",
  "buy-att/data": "Buy a card from AT&T’s public hand.",
  "buy-att/transit": "Gain permission to move along backbones this turn.",
  "buy-att/lease": "Use AT&T’s processes for actions this turn.",
  "botnet/plant": "Place a new face-down Payload at a legal clearing.",
  "botnet/flip": "Turn a Payload face-up and apply its effect.",
  "swarm/advance": "Move the Orchestrator and accompanying processes.",
  "scale/schedule": "Assign cards to the Workflow columns.",
  "crowd/install": "Spend a matching card to install a Detection Endpoint.",
  "crowd/secure": "Flip selected eligible Endpoints to Prevention.",
  "bears/ready":
    "Choose the active Cell and, when prompted, its off-grid region.",
};

export function expansionOptionHelp(command, prefix, value) {
  return prefix.length ? null : optionHelp[command + "/" + value];
}

export function expansionPanel(view, player, ownSheet = false) {
  const { faction, seat } = player;
  const { aws, att, botnet, swarm, scale, spacex, crowdstrike, bears } = view;
  const boardTokens = (owner, prefix) =>
    view.nodes.flatMap((node) =>
      (node.tokens ?? [])
        .filter(
          (token) =>
            token.faction === owner && (!prefix || token.name.includes(prefix)),
        )
        .map((token) => node.id + " · " + token.name),
    );
  const count = (value, name) =>
    h("li", {}, h("strong", {}, value), " " + name);
  const counts = (...items) =>
    h(
      "ul",
      { class: "public-counts" },
      items.map(([value, name]) => count(value, name)),
    );
  const section = (title, ...rows) => panel(title, ...rows);
  switch (faction) {
    case "AWS":
      if (!aws) break;
      return section(
        "Private Cloud",
        counts(
          [aws.cloud, "processes in cloud"],
          [aws.quotas.join(" / "), "remaining tier quotas"],
        ),
        h(
          "h3",
          { class: "service-heading" },
          "Managed services",
          info("Managed service", expansionHelp["Managed service"]),
        ),
        h(
          "ul",
          { class: "managed-services" },
          aws.catalog.map((service) =>
            h(
              "li",
              {
                class: "managed-service",
                "data-service": service.id,
                "data-enabled": String(service.enabled),
              },
              h(
                "div",
                { class: "managed-service-name" },
                h("strong", { class: "faction-text faction-aws" }, service.name),
                info(service.name, managedServiceRules[service.name]),
              ),
              h(
                "small",
                { class: "muted" },
                `Tier ${service.tier} · Reveal ${service.reveals}`,
              ),
              h(
                "small",
                {},
                service.used ? "Used" : service.enabled ? "Ready" : "Not enabled",
                aws.outage.includes(service.id) ? " · At risk of outage" : "",
              ),
            ),
          ),
        ),
        aws.revealed.length
          ? h("div", {}, h("h3", {}, "Revealed cards"), cards(aws.revealed, ""))
          : null,
      );
    case "AT&T":
      if (!att) break;
      return section(
        "Carrier accounts",
        list(
          ["Data", "Transit", "Lease"].map(
            (name, i) => name + " · Cost " + att.prices[i],
          ),
        ),
        h(
          "table",
          {},
          h(
            "thead",
            {},
            h(
              "tr",
              {},
              ["Faction", "Balance", "Committed", "Payments"].map((name) =>
                h("th", { scope: "col" }, name),
              ),
            ),
          ),
          h(
            "tbody",
            {},
            view.players.map((owner, i) =>
              h(
                "tr",
                {},
                h(
                  "th",
                  { scope: "row", class: factionClass(owner) },
                  owner.faction,
                ),
                ...[att.balance, att.committed, att.payments].map((values) =>
                  h("td", {}, values[i]),
                ),
              ),
            ),
          ),
        ),
        counts(
          ...att.exchangeSupply.map((amount, i) => [
            amount,
            ["Compute Exchanges", "Storage Exchanges", "Network Exchanges"][i] +
              " left",
          ]),
        ),
        h("h3", {}, "Public Data cards"),
        cards(att.hand, "No public cards available."),
      );
    case "Botnet":
      if (!botnet) break;
      return section(
        "Payloads",
        counts([botnet.supply, "Payloads in reserve"]),
        list(boardTokens("Botnet")),
        ownSheet && botnet.ownSupply
          ? counts(
              ...botnet.ownSupply.map((amount, i) => [
                amount,
                ["DDoS", "Lockout", "Blackmail", "Phishing"][i],
              ]),
            )
          : null,
      );
    case "AI Swarm":
      if (!swarm) break;
      return section(
        "Objective and Model Rack",
        h("p", {}, h("strong", {}, swarm.objective)),
        rack("Command", swarm.command),
        rack("Capacity", swarm.capacity),
        swarm.pending.length
          ? rack("Awaiting a rack choice", swarm.pending)
          : null,
        swarm.roll ? h("p", {}, "Overload roll · " + swarm.roll) : null,
        swarm.growth.length
          ? h("p", {}, "Growth clearings · " + swarm.growth.join(", "))
          : null,
        swarm.loot
          ? h(
              "p",
              {},
              "Loot available from " + view.players[swarm.loot - 1].faction,
            )
          : null,
      );
    case "Scale AI":
      if (!scale) break;
      return section(
        "Workflow and Training Sets",
        h(
          "div",
          { class: "expansion-columns" },
          scale.workflow.map((column, index) =>
            h(
              "section",
              {},
              h(
                "h3",
                {},
                ["Move", "Battle then Extract", "Move or Curate"][index],
              ),
              list(
                column.map((task) => task.name + (task.used ? " · Used" : "")),
              ),
            ),
          ),
        ),
        counts(
          ...scale.training.map((value, i) => [
            value,
            ["Text", "Image", "Audio"][i] + " training samples",
          ]),
        ),
        h("h3", {}, "Labeling Centers"),
        list(
          scale.centers.map(
            (center) =>
              center.type +
              " · " +
              (center.site ?? "In reserve") +
              (center.reverse ? " · Reverse" : ""),
          ),
        ),
        h("h3", {}, "Data Samples"),
        list(
          scale.samples
            .filter((sample) => sample.site)
            .map(
              (sample) =>
                sample.type +
                " · " +
                sample.site +
                (sample.value == null ? "" : " · Value " + sample.value),
            ),
        ),
      );
    case "SpaceX":
      if (!spacex) break;
      return section(
        "Ground stations and Constellation",
        list(boardTokens("SpaceX")),
        spacex.deployment
          ? h("p", {}, "Deploying at " + spacex.deployment)
          : null,
        h("h3", {}, "Constellation"),
        cards(spacex.constellation, "No Orbital cards have been discarded."),
        ownSheet
          ? h(
              "p",
              {},
              spacex.drawConstellation
                ? "Your next draw prefers the Constellation."
                : "Your draws use the regular Deck.",
            )
          : null,
      );
    case "CrowdStrike":
      if (!crowdstrike) break;
      return section(
        "Endpoints and Reserves",
        counts(
          [crowdstrike.reserves, "processes in Reserves"],
          [boardTokens("CrowdStrike", "Endpoint").length, "Endpoints placed"],
        ),
        list(boardTokens("CrowdStrike", "Endpoint")),
        h("h3", {}, "Cards in Review"),
        cards(crowdstrike.review, "No cards awaiting Review."),
      );
    case "Dancing Bears":
      if (!bears) break;
      return section(
        "Cells, Arsenal, and Assets",
        list(
          bears.cells.map((cell, index) =>
            h(
              "span",
              { class: "faction-detail-row" },
              h("strong", {}, cell.name),
              " · " + (cell.site ?? "Off the map"),
              index + 1 === bears.active
                ? " · Active"
                : cell.ready
                  ? " · Ready"
                  : " · Retired",
              info(cell.name, cell.ability),
            ),
          ),
        ),
        list(
          bears.arsenal.map((module) =>
            moduleLabel(module.name, module.ready ? " · Ready" : " · Exhausted"),
          ),
        ),
        counts(
          [bears.assets.length, "Assets"],
          [boardTokens("Dancing Bears", "Persistence").length, "Persistence"],
        ),
        list(
          bears.assets.map(
            (asset) =>
              view.players[asset.owner - 1].faction + " · " + asset.region,
          ),
        ),
        list(
          bears.operators.flatMap((operators, i) =>
            operators
              ? [view.regions[i].id + " · " + operators + " Operators"]
              : [],
          ),
        ),
      );
  }
  return null;
}

const plans = {
  AWS: [
    "Recruit in the Private Cloud",
    "Use the Console, Managed Services, then Enable",
    "Compile or draw",
  ],
  "AT&T": [
    "Open the carrier turn",
    "Commit Credits, open Exchanges, and compile or sell",
    "Set prices and receive revenue",
  ],
  Botnet: [
    "Compile, flip a Payload, then recruit",
    "Plant and swap Payloads, move, or battle",
    "Choose Overtime or draw",
  ],
  "AI Swarm": [
    "Resolve Cascade, place Overload, then select an Objective",
    "Compile, use Command, then Advance",
    "Place Overload and score",
  ],
  "Scale AI": [
    "Deploy, Pack, then Recruit",
    "Compile, then resolve Move, Extract, and Curate",
    "Schedule and shift Workflow tasks",
  ],
  SpaceX: [
    "Compile, then Reinforce or Reconnect",
    "Deploy or Escalate",
    "Retaliate, Uplink, then draw",
  ],
  CrowdStrike: [
    "Move, recruit, battle, or install",
    "Complete Stand Down",
    "Review, Compile or Draw, Secure, then Audit",
  ],
  "Dancing Bears": [
    "Ready a Cell",
    "Move, battle, Acquire, and take Operations",
    "Recruit, resolve Reset, then draw",
  ],
};

export function expansionTurnSheet(view, player) {
  const plan = plans[player.faction];
  if (!plan) return null;
  return turnSheet(
    view,
    player,
    plan.map((title) => [[null, title]]),
    expansionHelp[player.faction],
  );
}
