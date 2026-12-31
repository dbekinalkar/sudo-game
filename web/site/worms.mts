import { titleCase } from "./ui.mts";

export function wormName(player: { faction: string; profile?: string | null }) {
  return (
    player.faction + (player.profile ? " · " + titleCase(player.profile) : "")
  );
}
