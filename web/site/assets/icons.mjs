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

function gameIcon(image) {
  const icon = document.createElement("span");
  icon.className = "game-icon";
  icon.setAttribute("aria-hidden", "true");
  icon.style.setProperty("--icon-image", image);
  return icon;
}

function iconImage(file) {
  return `url("${new URL("icons/" + file, import.meta.url).href}")`;
}

export const uiIcon = (name) => gameIcon(iconImage("ui/" + name + ".svg"));

export function factionIconImage(seat, faction) {
  return iconImage(
    factionFiles.get(faction) ?? seatFiles[seat - 1] ?? defaultIcon,
  );
}

export const factionIcon = (seat, faction) => gameIcon(factionIconImage(seat, faction));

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

export const serviceIconImage = (name) => iconImage(serviceFiles.get(name) ?? defaultIcon);

export const serviceIcon = (name) => gameIcon(serviceIconImage(name));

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
    iconImage(tokenFiles.get(name) ?? factionFiles.get(faction) ?? defaultIcon),
  );
}

const modules = new Set([
  "Network Interface", "RAM", "Debugger", "Compiler",
  "Exploit", "CPU", "Data Cache", "Scanner",
]);

export function moduleIconImage(name) {
  return iconImage(modules.has(name)
    ? "modules/" + factionTone(name) + ".svg"
    : defaultIcon);
}

export const moduleIcon = (name) => gameIcon(moduleIconImage(name));
