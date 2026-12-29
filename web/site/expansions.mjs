import { expansionHelp, expansionTurnPlans, managedServiceRules } from "./descriptions.mjs";
import { element as h, panel } from "./ui.mjs";
import { factionClass, moduleIcon } from "./assets/icons.mjs";
import { info, turnSheet } from "./turn.mjs";

const moduleLabel = (name, state = "") =>
  h("span", { class: "faction-detail-row" }, moduleIcon(name), name + state);
function managedServiceTile(service, outage) {
  const status = service.broken
    ? "Broken"
    : service.enabled
      ? service.used ? "Enabled · Used" : "Enabled"
      : "Not enabled";
  const icon = service.broken ? "×" : service.enabled ? "✓" : "○";
  return h(
    "li",
    { class: "managed-service", "data-service": service.id, "data-enabled": String(service.enabled) },
    h("span", { class: "service-status", role: "img", "aria-label": status, title: status }, icon),
    h("strong", { class: "faction-text faction-aws" }, service.name),
    info(service.name, managedServiceRules[service.name]),
    outage.includes(service.id) ? h("small", { class: "muted" }, "At risk of outage") : null,
  );
}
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

export function expansionPanel(view, player, ownSheet = false) {
  const { faction, seat } = player;
  const { aws, att, botnet, swarm, scale, spacex, crowdstrike, bears } = view;
  const countTokens = (owner, name) =>
    view.nodes.reduce(
      (total, node) => total + (node.tokens ?? []).filter(
        (token) => token.faction === owner && token.name.includes(name),
      ).length,
      0,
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
        Object.entries(Object.groupBy(aws.catalog, ({ tier, reveals }) => `Tier ${tier} · Reveal ${reveals}`))
          .map(([title, services]) =>
            h("section", { class: "managed-service-track" },
              h("h4", {}, title),
              h("ul", { class: "managed-services" },
                services.map((service) => managedServiceTile(service, aws.outage)),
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
              (center.site ? "Deployed" : "In reserve") +
              (center.reverse ? " · Reverse" : ""),
          ),
        ),
        h("h3", {}, "Data Samples"),
        list(
          scale.samples
            .filter((sample) => sample.site && sample.value != null)
            .map((sample) => sample.type + " · Value " + sample.value),
        ),
      );
    case "SpaceX":
      if (!spacex) break;
      return section(
        "Constellation",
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
          [countTokens("CrowdStrike", "Endpoint"), "Endpoints placed"],
        ),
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
          [countTokens("Dancing Bears", "Persistence"), "Persistence"],
        ),
        list(bears.assets.map((asset) => view.players[asset.owner - 1].faction)),
      );
  }
  return null;
}

export function expansionTurnSheet(view, player) {
  if (player.faction === "SpaceX")
    return turnSheet(view, player, undefined, expansionHelp.SpaceX);
  const plan = expansionTurnPlans[player.faction];
  if (!plan) return null;
  return turnSheet(
    view,
    player,
    plan.map((title) => [[null, title]]),
    expansionHelp[player.faction],
  );
}
