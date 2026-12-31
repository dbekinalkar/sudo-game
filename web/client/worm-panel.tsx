import {
  FactionIcon,
  GameIcon,
  Info,
  Panel,
  SuitBadge,
  Text,
  useMatchUI,
} from "./components";
import { ModuleRack, RackModule } from "./module-rack";
import type { MatchView, ModuleChoice, Player } from "./view";

export function ProfileInfo({ profile }: { profile: string }) {
  const { assets } = useMatchUI();
  const rule = assets.profileAbilities[profile.toLowerCase()];
  return rule && <Info title={rule[0]}>{rule[1]}</Info>;
}

const trust = ["Neutral", "First aid", "Second aid", "Allied", "Hostile"];
const trackNames = ["CPU", "Data Cache", "RAM"];

type InventoryEntry = {
  name: string;
  ready: boolean;
  damaged: boolean;
  slot: number;
};

export function WormPanel({
  view,
  player,
  choice,
}: {
  view: MatchView;
  player: Player;
  choice?: ModuleChoice;
}) {
  const { assets } = useMatchUI();
  const worm = view.worms?.[player.seat - 1];
  if (!worm) return null;
  const tracks = new Map<string, InventoryEntry[]>(
    trackNames.map((name) => [name, []]),
  );
  const inventory: InventoryEntry[] = [];
  const damaged: InventoryEntry[] = [];
  for (const [index, module] of worm.modules.entries()) {
    const entry = { ...module, slot: index + 1 };
    const track = tracks.get(module.name);
    if (module.damaged) damaged.push(entry);
    else if (module.ready && track && track.length < 3) track.push(entry);
    else inventory.push(entry);
  }
  const tile = ({ name, ready, damaged, slot }: InventoryEntry) => {
    const legal = choice?.options?.find((option) => option.moduleSlot === slot);
    return (
      <RackModule
        key={slot}
        name={name}
        ready={ready}
        damaged={damaged}
        action={
          choice && legal
            ? {
                slot,
                pending: choice.pending,
                choose: () => choice.choose(legal.value),
              }
            : undefined
        }
      />
    );
  };
  return (
    <Panel
      heading={
        choice ? (
          <span className="faction-detail-row">
            <Text>{assets.ownerName(player)}</Text>
            <ProfileInfo profile={worm.profile} />
          </span>
        ) : (
          "Worm modules"
        )
      }
    >
      {Boolean(worm.damage) && <p>Pending module damage · {worm.damage}</p>}
      <div className="worm-storage">
        <ModuleRack name="Inventory" tiles={inventory.map(tile)} />
        <div className="worm-tracks">
          {[...tracks].map(([name, items]) => (
            <ModuleRack
              key={name}
              name={name + " track"}
              tiles={items.map(tile)}
              slots={3}
            />
          ))}
        </div>
        <ModuleRack name="Corrupted modules" tiles={damaged.map(tile)} />
      </div>
      <table className="trust-track">
        <caption>
          Relationships · Aid advances from Neutral toward Allied
        </caption>
        <thead>
          <tr>
            {trust.map((name) => (
              <th key={name} scope="col">
                {name}
              </th>
            ))}
          </tr>
        </thead>
        <tbody>
          <tr>
            {trust.map((name) => (
              <td key={name}>
                {view.players
                  .filter(
                    (rival, index) =>
                      rival.seat !== player.seat &&
                      !view.worms?.[index] &&
                      worm.relationships[index] === name,
                  )
                  .map((rival) => (
                    <span
                      key={rival.seat}
                      className={assets.factionClass(rival)}
                      title={rival.faction}
                    >
                      <FactionIcon player={rival} />
                      <span className="screen-reader">
                        <Text>{rival.faction}</Text>
                      </span>
                    </span>
                  ))}
              </td>
            ))}
          </tr>
        </tbody>
      </table>
      {worm.completed.length > 0 && (
        <div>
          <h3>Completed Subroutines</h3>
          <ul className="public-counts">
            {worm.completed.map(({ name, suit }, index) => (
              <li key={index}>
                <Text>{name + " · " + suit}</Text>
              </li>
            ))}
          </ul>
        </div>
      )}
    </Panel>
  );
}

export function SubroutineMarket({ view }: { view: MatchView }) {
  const { assets } = useMatchUI();
  const market = view.worms?.find(Boolean)?.market;
  return market ? (
    <Panel heading="Shared Subroutines">
      {market.length ? (
        <ul className="subroutine-market">
          {market.map(({ name, suit, cost }, index) => (
            <li className="subroutine-tile" key={index}>
              <strong>
                <Text>{name}</Text>
              </strong>
              <SuitBadge suit={suit} />
              <ul className="subroutine-cost" aria-label="Module cost">
                {cost.map((module, slot) => (
                  <li key={slot} title={module}>
                    <GameIcon image={assets.moduleImage(module)} />
                    <span className="screen-reader">{module}</span>
                  </li>
                ))}
              </ul>
            </li>
          ))}
        </ul>
      ) : (
        <p>No Subroutines available.</p>
      )}
    </Panel>
  ) : null;
}
