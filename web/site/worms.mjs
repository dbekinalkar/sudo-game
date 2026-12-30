import { titleCase } from "./ui.mjs";

export function wormName(player) {
  return (
    player.faction + (player.profile ? " · " + titleCase(player.profile) : "")
  );
}
