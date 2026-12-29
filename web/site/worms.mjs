import { moduleRules, profileAbilities } from "./descriptions.mjs";
import { button, element as h, panel, titleCase } from "./ui.mjs";
import { factionClass, factionIcon, moduleIcon } from "./assets/icons.mjs";
import { suitBadge } from "./rules.mjs";
import { info } from "./turn.mjs";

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
    const mark = damaged ? "!" : ready ? "✓" : "×";
    const glyph = moduleIcon(name);
    const legal = choice.options?.find((option) => option.moduleSlot === slot);
    return h(
      "li",
      {
        class: "module-tile worm-module",
        "data-module": name,
        "data-module-state": state.toLowerCase(),
      },
      h("div", { class: "module-tile-face" },
        legal
          ? button(glyph, () => choice.choose(legal.value), {
              class: "worm-module-action",
              "aria-label": name + " · " + state,
              "data-module-slot": slot,
              "data-choice-state": "selectable",
              disabled: choice.pending,
            })
          : h("span", { class: "module-symbol", role: "img", "aria-label": name, title: name }, glyph),
        info(name, moduleRules[name]),
      ),
      h("span", { class: "module-status", role: "img", "aria-label": state, title: state }, mark),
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
          { class: "subroutine-market" },
          market.map(({ name, suit, cost }) =>
            h(
              "li",
              { class: "subroutine-tile" },
              h("strong", {}, name),
              suitBadge(suit),
              h("ul", { class: "subroutine-cost", "aria-label": "Module cost" },
                cost.map((module) =>
                  h("li", { title: module },
                    moduleIcon(module),
                    h("span", { class: "screen-reader" }, module),
                  ),
                ),
              ),
            ),
          ),
        )
      : h("p", {}, "No Subroutines available."),
  );
}
