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
}: {
  progress: string;
  players: SummaryPlayer[];
}) {
  return (
    <section className="activity-summary" aria-label="Match summary">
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
