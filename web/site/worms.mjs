import { button, element as h, panel, titleCase } from "./ui.mjs";
import { factionClass, factionIcon, moduleIcon, moduleIcons } from "./assets/icons.mjs";
import { info } from "./turn.mjs";

import { profileAbilities } from "./worm-profiles.mjs";

export const wormHelp = {
  ...Object.fromEntries(Object.values(profileAbilities)),
  Brick: profileAbilities.saboteur[1],
  "Abandoned host":
    "Choose what to acquire from this host, or leave its modules in place. Available modules are visible only to you.",
  "Choose module damage":
    "Choose which of your own modules absorb damage before play continues.",
};

export function profileInfo(profile, startingModules) {
  const rule = profileAbilities[profile.toLowerCase()];
  if (!rule) return null;
  const [ability, text] = rule;
  return info(ability, startingModules
    ? h("div", {}, h("p", {}, text), h("p", {}, "Starting modules · " + startingModules.join(", ")))
    : text);
}

export function wormName(player) {
  return (
    player.faction + (player.profile ? " · " + titleCase(player.profile) : "")
  );
}

export const moduleRules = {
  "Network Interface": "Move between clearings. Entering a hostile clearing can require a second interface.",
  RAM: "Each ready RAM on its track increases the inventory limit by two.",
  Debugger: "Terminate an enemy process or, if none is present, another enemy piece in your clearing.",
  Compiler: "Pay a compile icon or repair a damaged module.",
  Exploit: "Initiate battle. Undamaged Exploits count toward your maximum rolled hits.",
  CPU: "A ready CPU on its track contributes to the modules you refresh in Init.",
  "Data Cache": "A ready Data Cache on its track contributes to your Sync draw.",
  Scanner: "Scan an abandoned host or power your profile's special action.",
};

const trust = ["Neutral", "First aid", "Second aid", "Allied", "Hostile"];
const trackNames = ["CPU", "Data Cache", "RAM"];

export function wormPanel(view, player, choice = {}, showProfile = true) {
  const worm = view.worms?.[player.seat - 1];
  if (!worm) return null;
  const tracks = new Map(trackNames.map((name) => [name, []]));
  const inventory = [];
  const damagedModules = [];
  for (const [index, module] of worm.modules.entries()) {
    const entry = { ...module, slot: index + 1 };
    const track = tracks.get(module.name);
    if (module.damaged) damagedModules.push(entry);
    else if (module.ready && track && track.length < 3) track.push(entry);
    else inventory.push(entry);
  }
  const tile = ({ name, ready, damaged, slot }) => {
    const state = damaged ? "Damaged" : ready ? "Ready" : "Exhausted";
    const glyph = moduleIcon(name);
    const legal = choice.options?.find((option) => option.moduleSlot === slot);
    return h("li", { class: "worm-module" },
      legal
        ? button(glyph, () => choice.choose(legal.value), {
            "aria-label": name + " · " + state,
            "data-module-slot": slot,
            "data-choice-state": "selectable",
            disabled: choice.pending,
          })
        : glyph,
      h("span", {}, state),
      info(name, moduleRules[name]),
    );
  };
  const rack = (name, modules) => h("section", {},
    h("h3", {}, name),
    h("ul", { class: "worm-rack" }, modules.length ? modules.map(tile) : h("li", { class: "muted" }, "Empty")),
  );
  return panel(
    showProfile
      ? h("span", { class: "faction-detail-row" }, wormName(player), profileInfo(worm.profile))
      : "Worm modules",
    worm.damage ? h("p", {}, "Pending module damage · " + worm.damage) : null,
    rack("Inventory", inventory),
    h("div", { class: "worm-tracks" }, [...tracks].map(([name, items]) => rack(name + " track", items))),
    rack("Corrupted modules", damagedModules),
    h("table", { class: "trust-track" },
      h("caption", {}, "Relationships · Aid advances from Neutral toward Allied"),
      h("thead", {}, h("tr", {}, ...trust.map((name) => h("th", { scope: "col" }, name)))),
      h("tbody", {}, h("tr", {}, ...trust.map((name) => h("td", {},
        view.players.filter((rival, index) =>
          rival.seat !== player.seat && !view.worms?.[index] && worm.relationships[index] === name,
        ).map((rival) => h("span", { class: factionClass(rival), title: rival.faction },
          factionIcon(rival.seat, rival.faction), h("span", { class: "screen-reader" }, rival.faction),
        )),
      )))),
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
