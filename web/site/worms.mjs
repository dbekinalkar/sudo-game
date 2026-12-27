import { element as h, panel, titleCase } from "./ui.mjs";
import { factionClass, moduleIcons } from "./assets/icons.mjs";
import { info } from "./turn.mjs";

export const profileAbilities = {
  thief: [
    "Steal",
    "Steal a card from an enemy at the Worm's clearing using a Scanner.",
  ],
  recycler: [
    "Salvage",
    "Use a ready Scanner to retrieve a matching card from the discard pile.",
  ],
  ranger: [
    "Hideout",
    "Use a Scanner to move off-grid and ready selected modules.",
  ],
  vagrant: [
    "Instigate",
    "Exhaust a Scanner to start a battle between an eligible attacker and defender here.",
  ],
  arbiter: [
    "Protector",
    "A defender at your clearing can add your undamaged Exploits to their maximum rolled hits. Gain 1 VP when enlisted.",
  ],
  saboteur: [
    "Brick",
    "Remove a ready Scanner to remove enemy pieces here and make the clearing unusable.",
  ],
  adventurer: [
    "Improvise",
    "Use any ready module in place of one specific Subroutine cost slot.",
  ],
  jumper: [
    "Jump",
    "Use a Scanner to jump to a different clearing anywhere on the map.",
  ],
  ronin: [
    "Swift Strike",
    "After a battle roll, you may spend an Exploit for a bonus hit.",
  ],
  cheat: [
    "Con",
    "Complete a Subroutine with two eligible unused modules instead of its printed costs.",
  ],
  gladiator: [
    "Duel",
    "Damage a module to remove an enemy process in your clearing and draw a card.",
  ],
  jailor: [
    "Coerce",
    "Select a matching card and module type. Use the coerced module as a payment later in the turn.",
  ],
};

export const wormHelp = {
  ...Object.fromEntries(Object.values(profileAbilities)),
  "Abandoned host":
    "Choose what to acquire from this host, or leave its modules in place. Available modules are visible only to you.",
  "Choose module damage":
    "Choose which of your own modules absorb damage before play continues.",
};

export function profileInfo(profile, modules) {
  const [ability, text] = profileAbilities[profile];
  return info(
    ability,
    `${text} Starting modules include ${modules.join(", ")}.`,
  );
}

export function wormName(player) {
  return (
    player.faction + (player.profile ? " · " + titleCase(player.profile) : "")
  );
}

export function wormPanel(view, player) {
  const worm = view.worms?.[player.seat - 1];
  if (!worm) return null;
  return panel(
    wormName(player),
    h(
      "p",
      {},
      worm.pawn,
      worm.pawn ? " · " : "",
      profileInfo(
        worm.profile,
        view.wormCatalog.find(({ name }) => name === worm.profile).modules,
      ),
    ),
    worm.damage ? h("p", {}, "Pending module damage · " + worm.damage) : null,
    h("h3", {}, "Inventory"),
    h(
      "ul",
      { class: "public-counts" },
      worm.modules.map(({ name, damaged, ready }, index) =>
        h(
          "li",
          {},
          index +
            1 +
            ". " +
            (moduleIcons[name] ?? "◇") +
            " " +
            name +
            (damaged ? " · Damaged" : ready ? "" : " · Exhausted"),
        ),
      ),
    ),
    h("h3", {}, "Relationships"),
    h(
      "ul",
      { class: "public-counts" },
      view.players.flatMap((rival, index) =>
        player.seat === rival.seat
          ? []
          : [
              h(
                "li",
                { class: factionClass(rival) },
                wormName(rival) + " · " + worm.relationships[index],
              ),
            ],
      ),
    ),
    worm.completed.length
      ? h(
          "div",
          {},
          h("h3", {}, "Completed Subroutines"),
          h(
            "ul",
            { class: "public-counts" },
            worm.completed.map(({ name, suit }) =>
              h("li", {}, name + " · " + suit),
            ),
          ),
        )
      : null,
  );
}

export function subroutineMarket(view) {
  const market = view.worms?.find(Boolean)?.market;
  if (!market) return null;
  return panel(
    "Shared Subroutines",
    market.length
      ? h(
          "ul",
          { class: "compact-list" },
          market.map(({ name, suit, cost }) =>
            h(
              "li",
              {},
              h("strong", {}, name),
              " · " +
                suit +
                " · " +
                cost
                  .map((module) => (moduleIcons[module] ?? "◇") + " " + module)
                  .join(" + "),
            ),
          ),
        )
      : h("p", {}, "No Subroutines available."),
  );
}
