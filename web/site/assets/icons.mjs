export const suitIcons = {
  Compute: "▣",
  Storage: "▤",
  Network: "⌁",
  Root: "◆",
  Orbital: "◉",
};

export const suitClass = (suit) => "suit-" + (suit ?? "").toLowerCase();

// Original silhouettes and line marks share a 24-unit grid and inherit faction color.
const factionPaths = new Map([
  ["Microsoft", "M3 10h7V4H3zM14 3h7v7h-7zM3 14h7v7H3zM14 14h7v7h-7z"],
  [
    "IBM",
    "M4 3h16v18H4zM4 9h16M4 15h16M8 6h4M8 12h4M8 18h4M16 6h.1M16 12h.1M16 18h.1",
  ],
  [
    "GNU",
    "M8 9C4 9 2 6 3 3c1 2 3 3 6 3h6c3 0 5-1 6-3 1 3-1 6-5 6l1 5-3 5h-4l-3-5zM9 13h.1M15 13h.1M11 16h2",
  ],
  ["Worm", "M3 19c0-6 7-1 7-6s-4-2-4-6a4 4 0 0 1 8 0v3h4l3-3M9 6h.1"],
  ["Worm 2", "M21 19c0-6-7-1-7-6s4-2 4-6a4 4 0 0 0-8 0v3H6L3 7M15 6h.1"],
  ["Virus", "M9 6l3-4 3 4 5 1-1 5 2 4-5 2-4 4-4-4-5-2 2-4-1-5zM12 9v6m-3-3h6"],
  ["AWS", "M6 18a4 4 0 1 1 1-8 5 5 0 0 1 9-2 5 5 0 1 1 2 10zM9 14h6"],
  [
    "AT&T",
    "M12 9v12m-4 0h8M8 13a6 6 0 0 1 0-8m8 0a6 6 0 0 1 0 8M5 15a9 9 0 0 1 0-12m14 0a9 9 0 0 1 0 12M12 7h.1",
  ],
  [
    "Botnet",
    "M8 8h8v8H8zM4 4h.1M20 4h.1M4 20h.1M20 20h.1M6 6l2 2m10-2-2 2m-8 8-2 2m10-2 2 2M11 12h2",
  ],
  [
    "AI Swarm",
    "M12 2l4 2v5l-4 2-4-2V4zM6 12l4 2v5l-4 2-4-2v-5zm12 0 4 2v5l-4 2-4-2v-5z",
  ],
  ["Scale AI", "M7 7h13v13H7zM4 17V4h13M10 16l3-4 2 2 2-3M10 10h.1"],
  [
    "SpaceX",
    "M8 15c0-5 5-10 13-12-2 8-7 13-12 13zm2 1-2 4-3 1 1-4m3-8-4 1-2 4h5m5 3 1 4 4-2 1-5M16 8h.1",
  ],
  [
    "CrowdStrike",
    "M12 3 4 6v6c0 4 3 7 8 9 5-2 8-5 8-9V6zM8.5 12l2.5 2.5 4.5-5",
  ],
  [
    "Dancing Bears",
    "M7 18c0-2 3-5 5-5s5 3 5 5-3 3-5 2-5 0-5-2zM5 11l-1-2m5 0V6m6 3V6m4 5 1-2",
  ],
]);

const seatPaths = [
  "M12 3l2.5 6.5L21 12l-6.5 2.5L12 21l-2.5-6.5L3 12l6.5-2.5z",
  "M5 5h14v14H5zM5 12h14",
  "M12 3l9 9-9 9-9-9z",
  "M5 17 12 5l7 12z",
];

function gameIcon(pathData) {
  const namespace = "http://www.w3.org/2000/svg";
  const svg = document.createElementNS(namespace, "svg");
  svg.setAttribute("class", "game-icon");
  svg.setAttribute("viewBox", "0 0 24 24");
  svg.setAttribute("aria-hidden", "true");
  svg.setAttribute("focusable", "false");
  const path = document.createElementNS(namespace, "path");
  path.setAttribute("d", pathData);
  svg.append(path);
  return svg;
}

export function factionIcon(seat, faction) {
  return gameIcon(
    factionPaths.get(faction) ?? seatPaths[seat - 1] ?? seatPaths[2],
  );
}

export const serviceIcons = {
  "Build Server": "BS",
  Mainframe: "MF",
  "License Generator": "LG",
  "Deployment Server": "DS",
  Distribution: "D",
  "Infected Host": "IH",
  "Abandoned host": "AH",
  "Data Center": "DC",
  "Billing Center": "BC",
  "GPU Cluster": "GPU",
  "Labeling Center": "LC",
};

export const factionTone = (faction) =>
  faction.toLowerCase().replace(/[^a-z0-9]+/g, "-");
export const factionClass = ({ seat, faction }) =>
  factionPaths.has(faction)
    ? "faction-" + factionTone(faction)
    : "seat-" + seat;

const tokenPaths = new Map([
  ["Microsoft HQ token", "M5 21V3m0 1h13l-2 4 2 4H5m5 9h9v-5h-9z"],
  ["License token", "M3 6h18v12H3zM7 12h4m3 1 2 2 3-5"],
  ["Adoption token", "M4 21V4h14l-3 4 3 4H4m4-4h4m-2-2v4"],
  ["Gateway", "M3 20V8l4-4h10l4 4v12M7 20v-8l5-4 5 4v8M9 16h6"],
  ["Exchange", "M4 8h16m-4-4 4 4-4 4M20 16H4m4-4-4 4 4 4"],
  ["Face-down Payload", "M5 4h14v16H5zM10 9a2 2 0 1 1 3 2l-1 2m0 3h.1"],
  ["DDoS", "M3 6h9m-9 6h9m-9 6h9M12 4l8 8-8 8"],
  ["Lockout", "M6 10h12v10H6zM9 10V7a3 3 0 0 1 6 0v3m-3 4v2"],
  ["Blackmail", "M5 4h14v16H5zM9 9h6m-6 4h6m-6 4h3"],
  ["Phishing", "M4 4h10v10a4 4 0 0 0 8 0v-2l-3 3M6 4v5"],
  ["Orchestrator", "M12 3l4 4-4 4-4-4zm0 8v4m-7 0h14M5 15v5m14-5v5m-7-5v5"],
  ["Overload", "M12 3 2 20h20zM13 8l-3 5h4l-3 4"],
  ["Text", "M4 5h16m-8 0v14m-4 0h8"],
  ["Image", "M3 5h18v14H3zm0 11 5-5 4 4 4-3 5 5M15 9h.1"],
  ["Audio", "M3 10h4l5-4v12l-5-4H3zm13-1a5 5 0 0 1 0 6m3-8a8 8 0 0 1 0 10"],
  ["StarLink", "M4 5c0 8 7 15 15 15L4 5zm8 8 4-4m0 0h4m-4 0V5M5 20l5-5"],
  ["StarShield", "M12 3 4 6v6c0 4 3 7 8 9 5-2 8-5 8-9V6zM12 8v8m-4-4h8"],
  ["Detection Endpoint", "M3 12s4-5 9-5 9 5 9 5-4 5-9 5-9-5-9-5zM12 10v4"],
  ["Prevention Endpoint", "M12 3 4 6v6c0 4 3 7 8 9 5-2 8-5 8-9V6zM8 12h8"],
  [
    "Persistence",
    "M6 10a6 6 0 0 1 10-4l3 3m0-5v5h-5m4 5a6 6 0 0 1-10 4l-3-3m0 5v-5h5",
  ],
  ["Bricked clearing", "M4 5h16v14H4zM4 12h16M9 5v7m6 0v7"],
]);

export function tokenIcon(name, faction) {
  return gameIcon(
    tokenPaths.get(name) ?? factionPaths.get(faction) ?? seatPaths[2],
  );
}

export const moduleIcons = {
  "Network Interface": "⌁",
  RAM: "▤",
  Debugger: "⌖",
  Compiler: "⟫",
  Exploit: "ϟ",
  CPU: "▣",
  "Data Cache": "▰",
  Scanner: "◉",
};
