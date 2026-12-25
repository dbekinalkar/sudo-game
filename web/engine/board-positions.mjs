import { readFileSync } from "node:fs";

const source = readFileSync(
  new URL("../../design/game/MAPS.md", import.meta.url),
  "utf8",
);
const maps = {};

function table(section, heading) {
  const rows = section
    .split(new RegExp(`^### ${heading}\\s*$`, "m"))[1]
    ?.trim()
    .split(/\n\n/)[0];
  return (
    rows
      ?.split("\n")
      .slice(2)
      .map((row) =>
        row
          .split("|")
          .slice(1, -1)
          .map((cell) => cell.trim()),
      ) ?? []
  );
}

for (const section of source.split(/^## /m).slice(1)) {
  const nodes = table(section, "Nodes");
  if (!nodes.length) continue;
  const range = (index) => {
    const values = nodes.map((row) => Number(row[index]));
    return [Math.min(...values), Math.max(...values)];
  };
  const xRange = range(1);
  const yRange = range(2);
  const scale = (value, [min, max]) =>
    Math.round(9 + ((value - min) / (max - min)) * 82);
  const points = Object.fromEntries(
    [...nodes, ...table(section, "Boundary points")].map(([name, x, y]) => [
      name,
      [scale(Number(x), xRange), scale(Number(y), yRange)],
    ]),
  );
  const special = Object.fromEntries(
    table(section, "Links")
      .filter(([, state]) => state === "Bridge" || state === "Barrier")
      .map(([pair, state]) => [
        pair.split("–").sort().join("-"),
        state.toLowerCase(),
      ]),
  );
  const regions = table(section, "Off-grid regions").map(([id, boundary]) => [
    id,
    boundary.split(", "),
  ]);
  maps[section.split("\n")[0].toLowerCase()] = { points, special, regions };
}

if (Object.keys(maps).length !== 6)
  throw new Error("Expected six map coordinate tables.");
process.stdout.write(JSON.stringify(maps));
