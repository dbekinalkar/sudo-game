export const suitIcons = {
  Compute: "▣",
  Storage: "▤",
  Network: "⌁",
  Root: "◆",
  Orbital: "◉",
};

export const suitClass = (suit) => "suit-" + (suit ?? "").toLowerCase();

const factionFiles = new Map([
  ["Microsoft", "factions/microsoft.svg"],
  ["IBM", "factions/ibm.svg"],
  ["GNU", "factions/gnu.svg"],
  ["Worm", "factions/worm.svg"],
  ["Worm 2", "factions/worm-2.svg"],
  ["Virus", "factions/virus.svg"],
  ["AWS", "factions/aws.svg"],
  ["AT&T", "factions/at-t.svg"],
  ["Botnet", "factions/botnet.svg"],
  ["AI Swarm", "factions/ai-swarm.svg"],
  ["Scale AI", "factions/scale-ai.svg"],
  ["SpaceX", "factions/spacex.svg"],
  ["CrowdStrike", "factions/crowdstrike.svg"],
  ["Dancing Bears", "factions/dancing-bears.svg"],
]);

const seatFiles = [
  "seats/seat-1.svg",
  "seats/seat-2.svg",
  "seats/seat-3.svg",
  "seats/seat-4.svg",
];
const defaultIcon = seatFiles[2];

function gameIcon(file) {
  const icon = document.createElement("span");
  icon.className = "game-icon";
  icon.setAttribute("aria-hidden", "true");
  const image = new URL("icons/" + file, import.meta.url);
  icon.style.setProperty("--icon-image", `url("${image.href}")`);
  return icon;
}

export const uiIcon = (name) => gameIcon("ui/" + name + ".svg");

export function factionIcon(seat, faction) {
  return gameIcon(
    factionFiles.get(faction) ?? seatFiles[seat - 1] ?? defaultIcon,
  );
}

const serviceFiles = new Map([
  ["Build Server", "buildings/build-server.svg"],
  ["Mainframe", "buildings/mainframe.svg"],
  ["License Generator", "buildings/license-generator.svg"],
  ["Deployment Server", "buildings/deployment-server.svg"],
  ["Distribution", "buildings/distribution.svg"],
  ["Infected Host", "buildings/infected-host.svg"],
  ["Abandoned host", "buildings/abandoned-host.svg"],
  ["Data Center", "buildings/data-center.svg"],
  ["Billing Center", "buildings/billing-center.svg"],
  ["GPU Cluster", "buildings/gpu-cluster.svg"],
  ["Labeling Center", "buildings/labeling-center.svg"],
]);

export function serviceIcon(name) {
  return gameIcon(serviceFiles.get(name) ?? defaultIcon);
}

export const factionTone = (faction) =>
  faction.toLowerCase().replace(/[^a-z0-9]+/g, "-");
export const factionClass = ({ seat, faction }) =>
  factionFiles.has(faction)
    ? "faction-" + factionTone(faction)
    : "seat-" + seat;

const tokenFiles = new Map([
  ["Microsoft HQ token", "tokens/microsoft-hq-token.svg"],
  ["License token", "tokens/license-token.svg"],
  ["Adoption token", "tokens/adoption-token.svg"],
  ["Gateway", "tokens/gateway.svg"],
  ["Exchange", "tokens/exchange.svg"],
  ["Face-down Payload", "tokens/face-down-payload.svg"],
  ["DDoS", "tokens/ddos.svg"],
  ["Lockout", "tokens/lockout.svg"],
  ["Blackmail", "tokens/blackmail.svg"],
  ["Phishing", "tokens/phishing.svg"],
  ["Orchestrator", "tokens/orchestrator.svg"],
  ["Overload", "tokens/overload.svg"],
  ["Text", "tokens/text.svg"],
  ["Image", "tokens/image.svg"],
  ["Audio", "tokens/audio.svg"],
  ["StarLink", "tokens/starlink.svg"],
  ["StarShield", "tokens/starshield.svg"],
  ["Detection Endpoint", "tokens/detection-endpoint.svg"],
  ["Prevention Endpoint", "tokens/prevention-endpoint.svg"],
  ["Persistence", "tokens/persistence.svg"],
  ["Bricked clearing", "tokens/bricked-clearing.svg"],
]);

export function tokenIcon(name, faction) {
  return gameIcon(
    tokenFiles.get(name) ?? factionFiles.get(faction) ?? defaultIcon,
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

export function moduleIcon(name) {
  return gameIcon(Object.hasOwn(moduleIcons, name)
    ? "modules/" + factionTone(name) + ".svg"
    : defaultIcon);
}
