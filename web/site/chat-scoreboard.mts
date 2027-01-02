export interface ChatScoreboard {
  progress: string;
  players: { name: string; faction: string; score: number | null }[];
}

export interface ChatLobby {
  settings: string[];
  seats: { name: string; faction: string; ready: boolean; occupied: boolean; avatar?: string }[];
}

const factionColors: Record<string, string> = {
  Microsoft: "#ff9d58", IBM: "#8bb5ff", GNU: "#70d99b", Virus: "#e0ec65",
  Worm: "#b9bbbd", "Worm 2": "#97afbe", AWS: "#edca98", "AT&T": "#66dee6",
  Botnet: "#c9a0f5", "AI Swarm": "#ff858e", "Scale AI": "#f4f5f7",
  SpaceX: "#aac275", CrowdStrike: "#d09b7f", "Dancing Bears": "#e6ddd7",
};

function xml(value: string, limit = 22) {
  const chars = Array.from(value.replace(/[\u0000-\u001f\u007f]/g, " "));
  const text = chars.length > limit ? chars.slice(0, limit - 1).join("") + "…" : chars.join("");
  return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
}

export function chatLobbySvg({ settings, seats }: ChatLobby) {
  const top = 55 + settings.length * 15;
  const height = top + seats.length * 38 + 10;
  const options = settings.map((label, index) =>
    `<text x="16" y="${51 + index * 15}" font-size="11" fill="#c1c9c2">${xml(label, 65)}</text>`).join("");
  const rows = seats.map(({ name, faction, ready, occupied, avatar }, index) => {
    const y = top + index * 38;
    const status = occupied ? (ready ? "Ready" : "Not ready") : "";
    const photo = avatar && /^data:image\/png;base64,[A-Za-z0-9+/=]+$/.test(avatar)
      ? `<clipPath id="a${index}"><circle cx="31" cy="${y + 19}" r="13"/></clipPath>
<image x="18" y="${y + 6}" width="26" height="26" clip-path="url(#a${index})" href="${avatar}"/>`
      : `<text x="31" y="${y + 23}" text-anchor="middle" font-size="11">${index + 1}</text>`;
    return `<path d="M16 ${y}H384" stroke="#3b403d"/>
<circle cx="31" cy="${y + 19}" r="13" fill="#303833"/>${photo}
<text x="54" y="${y + 18}" font-size="13">${xml(name, 30)}</text>
<text x="54" y="${y + 31}" font-size="10" fill="${factionColors[faction] ?? "#c1c9c2"}">${xml(faction)}</text>
<text x="384" y="${y + 24}" text-anchor="end" font-size="12" fill="${ready ? "#70d99b" : "#c1c9c2"}">${status}</text>`;
  }).join("");
  return `<svg width="800" height="${height * 2}" viewBox="0 0 400 ${height}" xmlns="http://www.w3.org/2000/svg">
<rect width="400" height="${height}" fill="#181a1a"/>
<g font-family="DejaVu Sans, sans-serif" fill="#ecefea">
<text x="16" y="29" font-size="19">SUDO</text>
<text x="384" y="28" text-anchor="end" font-size="13" fill="#c1c9c2">Lobby · ${seats.filter((seat) => seat.occupied).length}/${seats.length} seated</text>
${options}${rows}</g></svg>`;
}

export function chatScoreboardSvg({ progress, players }: ChatScoreboard) {
  const rows = players.map(({ faction, name, score }, index) => {
    const y = 80 + 30 * index;
    return `<text y="${y}" x="16" fill="${factionColors[faction] ?? "#ecefea"}">${xml(faction)}</text>
<text y="${y}" x="190">${xml(name)}</text><text y="${y}" x="384" text-anchor="end">${score ?? "—"}</text>
<path d="M12 ${y + 10}H388" stroke="#3b403d"/>`;
  }).join("");
  return `<svg width="800" height="450" viewBox="0 0 400 225" xmlns="http://www.w3.org/2000/svg">
<rect width="400" height="225" fill="#181a1a"/>
<g font-family="DejaVu Sans, sans-serif" fill="#ecefea" font-size="14">
<text x="12" y="28" font-size="19">SUDO</text>
<text x="388" y="27" text-anchor="end" font-size="13" fill="#c1c9c2">${xml(progress, 40)}</text>
<g fill="#c1c9c2" font-size="12">
<text x="16" y="51">Faction</text><text x="190" y="51">Player</text>
<text x="384" y="51" text-anchor="end">VP</text></g>
<path d="M12 60H388" stroke="#3b403d"/>
${rows}</g></svg>`;
}
