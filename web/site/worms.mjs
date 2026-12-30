import { profileAbilities } from "./descriptions.mjs";
import { element as h, titleCase } from "./ui.mjs";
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
