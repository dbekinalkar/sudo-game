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
  Virus: { glyph: "✹", name: "Virus" },
};

export const serviceIcons = {
  "Build Server": "BS",
  Mainframe: "MF",
  "License Generator": "LG",
  "Deployment Server": "DS",
  Distribution: "D",
  "Infected Host": "IH",
  "Abandoned host": "AH",
};

export function factionIcon(seat, faction) {
  return (
    factionIcons[faction] ?? {
      glyph: seatIcons[seat - 1] ?? "◇",
      name: "Seat " + seat,
    }
  );
}

export const factionClass = ({ seat, faction }) =>
  factionIcons[faction] ? "faction-" + faction.toLowerCase() : "seat-" + seat;
