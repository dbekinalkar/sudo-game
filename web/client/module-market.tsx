import {
  FactionIcon,
  GameIcon,
  Info,
  ModuleTile,
  Panel,
  Text,
  useMatchUI,
} from "./components";
import type { MatchView, Player } from "./view";

interface Tile {
  key: string;
  name: string;
  location: string;
  owner?: Player;
  state?: "Ready" | "Exhausted" | "Damaged";
}

function marketTiles(view: MatchView) {
  const copies: Tile[] = [];
  const starters: Tile[] = [];
  for (const { name, available, owners } of view.moduleMarket ?? []) {
    for (let index = 0; index < available; index++)
      copies.push({
        key: `stock-${name}-${index}`,
        name,
        location: "Available to compile",
      });
    for (const [index, count] of owners.entries()) {
      for (let copy = 0; copy < count; copy++)
        copies.push({
          key: `compiled-${index}-${name}-${copy}`,
          name,
          owner: view.players[index],
          location: "Compiled",
        });
    }
  }
  for (const [index, player] of view.players.entries()) {
    for (const [slot, module] of (
      view.worms?.[index]?.modules ?? []
    ).entries()) {
      const group = module.starting ? starters : copies;
      group.push({
        key: `worm-${index}-${slot}-${module.name}`,
        name: module.name,
        owner: player,
        location: module.starting ? "Worm starting module" : "Worm modules",
        state: module.damaged
          ? "Damaged"
          : module.ready
            ? "Ready"
            : "Exhausted",
      });
    }
    if (player.faction === "AI Swarm" && view.swarm) {
      for (const [track, label] of [
        ["command", "Command rack"],
        ["capacity", "Capacity rack"],
      ] as const) {
        view.swarm[track].forEach((name, slot) =>
          copies.push({
            key: `swarm-${index}-${track}-${slot}-${name}`,
            name,
            owner: player,
            location: label,
          }),
        );
      }
    }
    if (player.faction === "Dancing Bears" && view.bears) {
      view.bears.arsenal.forEach(({ name, ready }, slot) =>
        copies.push({
          key: `arsenal-${index}-${slot}-${name}`,
          name,
          owner: player,
          location: "Arsenal",
          state: ready ? "Ready" : "Exhausted",
        }),
      );
    }
  }
  return { copies, starters };
}

export function ModuleMarket({ view }: { view: MatchView }) {
  const { assets } = useMatchUI();
  if (!view.moduleMarket) return null;
  const { copies, starters } = marketTiles(view);
  const tiles = (items: Tile[]) => (
    <ul className="module-grid">
      {items.map(({ key, name, owner, location, state }) => (
        <ModuleTile
          key={key}
          name={name}
          className={owner && assets.factionClass(owner)}
          owner={owner?.faction}
        >
          <div className="module-tile-face">
            <GameIcon image={assets.moduleImage(name)} />
            <Info title={name}>
              <div>
                <p>
                  <Text>{assets.rules[name] ?? ""}</Text>
                </p>
                <dl className="player-summary">
                  <dt>Owner</dt>
                  <dd>
                    <Text>{owner ? assets.ownerName(owner) : "Unclaimed"}</Text>
                  </dd>
                  <dt>Location</dt>
                  <dd>
                    <Text>{location}</Text>
                  </dd>
                  {state && (
                    <>
                      <dt>State</dt>
                      <dd>{state}</dd>
                    </>
                  )}
                </dl>
              </div>
            </Info>
          </div>
          <span className="screen-reader">
            <Text>{name + " · " + (owner?.faction ?? location)}</Text>
          </span>
          {owner && <FactionIcon player={owner} />}
        </ModuleTile>
      ))}
    </ul>
  );
  return (
    <Panel heading="Modules">
      {copies.length ? (
        tiles(copies)
      ) : (
        <p className="muted">No modules in play.</p>
      )}
      {starters.length > 0 && (
        <section>
          <h3>
            <Text>Worm starting modules</Text>
          </h3>
          {tiles(starters)}
        </section>
      )}
    </Panel>
  );
}
