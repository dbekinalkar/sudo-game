import { rules, factionNotes } from "./descriptions.mjs";
export { rules } from "./descriptions.mjs";
import { suitClass, suitIcons } from "./assets/icons.mjs";
export { suitClass, suitIcons } from "./assets/icons.mjs";
import { catalog } from "./cards.mjs";
import { element as h, panel } from "./ui.mjs";

const flavor = {
  "Kernel Interrupt": "The scheduler has other plans.",
  Firewall: "Some packets never make it through.",
  "Cron Job": "It runs whether you remember it or not.",
  SSH: "A narrow door into a larger system.",
  "Packet Sniffer": "Traffic tells a story.",
};

export function cardRule(card) {
  return catalog[card.name + ":" + card.suit];
}

export function suitBadge(suit) {
  return h(
    "span",
    { class: "suit-tag " + suitClass(suit) },
    `${suitIcons[suit] ?? "◇"} · ${suit}`,
  );
}

function compileCost(cost) {
  if (cost === "—") return "Not applicable";
  if (cost === "0" || cost?.toLowerCase() === "free") return "Free";
  return (
    cost?.split(" + ").map((part) => {
      const [suit] = part.split(" ");
      return h(
        "span",
        { class: suitClass(suit) },
        h("span", { "aria-hidden": "true" }, suitIcons[suit] ?? "◇"),
        " " + part,
      );
    }) ?? "Unknown"
  );
}

export function cardTile(card, action) {
  const rule = cardRule(card);
  return h(
    "article",
    {
      class: "card-tile " + suitClass(card.suit),
      "data-card": card.id,
      tabindex: -1,
    },
    suitBadge(card.suit),
    h("h3", {}, card.name),
    rule
      ? h(
          "dl",
          { class: "card-facts" },
          h("dt", {}, "Type"),
          h("dd", {}, rule.type),
          h("dt", {}, "Compile cost"),
          h("dd", { class: "compile-cost" }, compileCost(rule.cost)),
        )
      : null,
    h(
      "p",
      {},
      rule?.effect ?? "See its faction reference for timing and cost.",
    ),
    flavor[card.name] ? h("p", { class: "flavor" }, flavor[card.name]) : null,
    action,
  );
}

export function factionGuide(name) {
  const note = factionNotes[name === "Worm 2" ? "Worm" : name];
  if (!note) return null;
  return panel(
    name,
    h("p", { class: "flavor" }, note[0]),
    h("p", {}, note[1]),
  );
}
