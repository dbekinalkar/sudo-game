export const suitIcons = {
  Compute: "▣",
  Storage: "▤",
  Network: "⌁",
  Root: "◆",
  Orbital: "◉",
};

export const suitClass = (suit) => "suit-" + (suit ?? "").toLowerCase();

const seatIcons = ["✦", "☷", "⟐", "✿"];
const factionIcons = {
  Microsoft: { glyph: "▦", name: "Microsoft" },
  IBM: { glyph: "▥", name: "IBM mainframe" },
  GNU: { glyph: "⚙", name: "GNU" },
  Worm: { glyph: "∿", name: "Worm" },
  "Worm 2": { glyph: "≋", name: "Worm 2" },
  Virus: { glyph: "✹", name: "Virus" },
  AWS: { glyph: "☁", name: "AWS" },
  "AT&T": { glyph: "⊣", name: "AT&T" },
  Botnet: { glyph: "⌬", name: "Botnet" },
  "AI Swarm": { glyph: "⬡", name: "AI Swarm" },
  "Scale AI": { glyph: "▧", name: "Scale AI" },
  SpaceX: { glyph: "◉", name: "SpaceX" },
  CrowdStrike: { glyph: "✚", name: "CrowdStrike" },
  "Dancing Bears": { glyph: "✣", name: "Dancing Bears" },
};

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

export function factionIcon(seat, faction) {
  return (
    factionIcons[faction] ?? {
      glyph: seatIcons[seat - 1] ?? "◇",
      name: "Seat " + seat,
    }
  );
}

export const factionTone = (faction) =>
  faction.toLowerCase().replace(/[^a-z0-9]+/g, "-");
export const factionClass = ({ seat, faction }) =>
  factionIcons[faction] ? "faction-" + factionTone(faction) : "seat-" + seat;

export const extraTokenIcons = {
  "Microsoft HQ token": "HQ",
  Gateway: "GW",
  Exchange: "EX",
  "Face-down Payload": "?",
  DDoS: "DD",
  Lockout: "LK",
  Blackmail: "BM",
  Phishing: "PH",
  Orchestrator: "OR",
  Overload: "OL",
  Text: "TX",
  Image: "IM",
  Audio: "AU",
  StarLink: "SL",
  StarShield: "SS",
  "Detection Endpoint": "DE",
  "Prevention Endpoint": "PE",
  Persistence: "PS",
};

export const tokenIcons = {
  licenses: { glyph: "▱", name: "License token", faction: "microsoft" },
  adoption: { glyph: "⚑", name: "Adoption token", faction: "gnu" },
};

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
