interface SummaryPlayer {
  seat: number;
  faction: string;
  factionClass?: string;
  name: string;
  score: number | null;
}

export function ActivitySummary({
  progress,
  players,
  summaryRef,
}: {
  progress: string;
  players: SummaryPlayer[];
  summaryRef?: Ref<HTMLElement>;
}) {
  return (
    <section
      ref={summaryRef}
      className="activity-summary"
      aria-label="Match summary"
    >
      <header>
        <h1>SUDO</h1>
        <span>{progress}</span>
      </header>
      <table>
        <thead>
          <tr>
            <th scope="col">Faction</th>
            <th scope="col">Player</th>
            <th scope="col">VP</th>
          </tr>
        </thead>
        <tbody>
          {players.map(({ seat, faction, factionClass, name, score }) => (
            <tr key={seat}>
              <td className={factionClass} title={faction}>
                {faction}
              </td>
              <td title={name}>
                <bdi>{name}</bdi>
              </td>
              <td
                aria-label={
                  score === null ? "Scoring marker removed" : undefined
                }
              >
                {score ?? "—"}
              </td>
            </tr>
          ))}
        </tbody>
      </table>
    </section>
  );
}
import type { Ref } from "react";

export function scoreboardImage(summary: HTMLElement): Promise<Blob> {
  const table = summary.querySelector("table");
  const heading = summary.querySelector("h1");
  const progress = summary.querySelector("header span");
  const canvas = document.createElement("canvas");
  const context = canvas.getContext("2d");
  if (!table || !heading || !progress || !context)
    throw new Error("The scoreboard image could not be created.");

  const width = 400;
  const height = 225;
  canvas.width = width * 2;
  canvas.height = height * 2;
  context.scale(2, 2);
  const style = getComputedStyle(summary);
  const color = (name: string) =>
    style.getPropertyValue("--match-" + name).trim();
  context.fillStyle = color("background");
  context.fillRect(0, 0, width, height);
  context.textBaseline = "middle";
  context.fillStyle = color("text");
  context.font = "bold 18px system-ui, sans-serif";
  context.fillText(heading.textContent ?? "", 12, 23);
  context.textAlign = "right";
  context.fillStyle = color("secondary");
  context.font = "13px system-ui, sans-serif";
  context.fillText(progress.textContent ?? "", width - 12, 23);

  for (const [index, row] of Array.from(table.rows).entries()) {
    const y = 50 + index * 30;
    context.font =
      index === 0
        ? "bold 12px system-ui, sans-serif"
        : "14px system-ui, sans-serif";
    for (const [column, cell] of Array.from(row.cells).entries()) {
      const right = column === 2;
      const x = column === 0 ? 16 : right ? width - 16 : 191;
      context.textAlign = right ? "right" : "left";
      context.fillStyle =
        index === 0 ? color("secondary") : getComputedStyle(cell).color;
      const text = cell.textContent?.trim() ?? "";
      const maxWidth = right ? 40 : column === 0 ? 163 : 145;
      const characters = Array.from(text);
      if (context.measureText(text).width > maxWidth) {
        while (context.measureText(characters.join("") + "…").width > maxWidth)
          characters.pop();
        characters.push("…");
      }
      context.fillText(characters.join(""), x, y);
    }
    context.fillStyle = color("line");
    context.fillRect(12, y + 14, width - 24, 1);
  }
  return new Promise((resolve, reject) =>
    canvas.toBlob((blob) => {
      if (blob) resolve(blob);
      else reject(new Error("The scoreboard image could not be created."));
    }, "image/png"),
  );
}
