import { readFileSync } from "node:fs";

const source = readFileSync(
  new URL("../../design/game/DECKS.md", import.meta.url),
  "utf8",
);
const cards: Record<string, { cost: string; type: string; effect: string }> = {};
for (const line of source.split("\n")) {
  if (!line.startsWith("| ")) continue;
  const [name, printing, copies, cost, type, effect] = line
    .slice(1, -1)
    .split("|")
    .map((cell) => cell.trim());
  const suit = printing?.split(" ")[0];
  if (
    !/^\d+$/.test(copies) ||
    !["Compute", "Storage", "Network", "Root", "Orbital"].includes(suit) ||
    !effect
  )
    continue;
  cards[name + ":" + suit] = { cost, type, effect: effect.replaceAll("*", "") };
}
if (Object.keys(cards).length < 50)
  throw new Error("The SUDO card catalog is incomplete.");
process.stdout.write(JSON.stringify(cards));
