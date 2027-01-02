export interface ChatScoreboard {
  progress: string;
  players: { name: string; faction: string; score: number | null }[];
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
