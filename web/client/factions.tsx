import type { ReactNode } from "react";
import {
  Button,
  CardTile,
  FactionIcon,
  GameIcon,
  Info,
  Panel,
  StatusMark,
  SuitBadge,
  Text,
  useMatchUI,
} from "./components";
import { ExpansionPanel } from "./expansion-panels";
import type { MatchView, ModuleChoice, Player, TurnPlan } from "./view";
import { ProfileInfo, SubroutineMarket, WormPanel } from "./worm-panel";

const phases = ["Init", "Run", "Sync"];
const suits = ["Compute", "Storage", "Network"];

export function FactionTabs({
  view,
  group,
  seat,
  choose,
  children,
}: {
  view: MatchView;
  group: "players" | "sheet";
  seat: number;
  choose: (seat: number) => void;
  children: ReactNode;
}) {
  const { assets } = useMatchUI();
  const id = `faction-${group}`;
  const label =
    group === "players"
      ? "Public information by faction"
      : "Turn sheets by faction";
  return (
    <div className="faction-browser">
      <div
        className="faction-tabs"
        role="tablist"
        aria-label={label}
        onKeyDown={(event) => {
          const last = view.players.length;
          const next = {
            ArrowLeft: seat === 1 ? last : seat - 1,
            ArrowRight: seat === last ? 1 : seat + 1,
            Home: 1,
            End: last,
          }[event.key];
          if (!next) return;
          event.preventDefault();
          choose(next);
        }}
      >
        {view.players.map((player) => (
          <Button
            key={player.seat}
            id={`${id}-${player.seat}`}
            className={assets.factionClass(player)}
            role="tab"
            data-rival={group === "players" ? player.seat : undefined}
            aria-controls={`${id}-panel`}
            aria-selected={seat === player.seat}
            tabIndex={seat === player.seat ? 0 : -1}
            onClick={() => choose(player.seat)}
          >
            <FactionIcon player={player} />
            <Text>
              {player.faction === "Unassigned"
                ? "Seat " + player.seat
                : assets.ownerName(player)}
            </Text>
          </Button>
        ))}
      </div>
      <div
        id={`${id}-panel`}
        className="faction-subpanel"
        role="tabpanel"
        aria-labelledby={`${id}-${seat}`}
        tabIndex={0}
      >
        {children}
      </div>
    </div>
  );
}

function Queue({ view }: { view: MatchView }) {
  const { assets } = useMatchUI();
  const queue = view.ibm;
  if (!queue) return null;
  const columns = ["Recruit", "Move", "Battle", "Build"];
  const active = view.players[view.active - 1].faction === "IBM";
  const pending = active && view.response && queue.lastColumn;
  return (
    <Panel heading={<Text>IBM job queue</Text>}>
      {!pending && (
        <p className="muted">
          {queue.running ? (
            queue.next ? (
              "Next column · " +
              (columns.find(
                (column) => column.toLowerCase() === queue.next?.toLowerCase(),
              ) ?? queue.next)
            ) : (
              "Queue complete"
            )
          ) : (
            <Text>Jobs execute in column order during Run.</Text>
          )}
        </p>
      )}
      <div className="queue-columns">
        {columns.map((column) => (
          <section
            key={column}
            className={`job-column${active && queue.next?.toLowerCase() === column.toLowerCase() ? " next-job" : ""}`}
          >
            <h3>{column}</h3>
            <ol>
              {queue.jobs
                .filter(
                  (job) => job.column.toLowerCase() === column.toLowerCase(),
                )
                .map((job) => {
                  const resolving =
                    pending &&
                    queue.lastColumn.toLowerCase() === column.toLowerCase() &&
                    queue.lastIndex === job.index;
                  const status = resolving
                    ? "Resolving"
                    : job.done
                      ? "Complete"
                      : "Queued";
                  return (
                    <li
                      key={job.index}
                      className={
                        assets.suitClass(job.suit) +
                        (resolving ? " resolving-job" : "")
                      }
                    >
                      <span className="job-number">{job.index}</span>
                      <StatusMark name={job.suit} className="job-suit">
                        {assets.suitIcons[job.suit] ?? "◇"}
                      </StatusMark>
                      <StatusMark name={status} className="job-status">
                        {resolving ? "↻" : job.done ? "✓" : "○"}
                      </StatusMark>
                    </li>
                  );
                })}
            </ol>
          </section>
        ))}
      </div>
    </Panel>
  );
}

function MicrosoftTracks({ tracks }: { tracks: MatchView["microsoftTracks"] }) {
  const { assets } = useMatchUI();
  if (!tracks) return null;
  const services = [
    ["license", "License Generator"],
    ["server", "Build Server"],
    ["update", "Deployment Server"],
  ];
  return (
    <Panel heading={<Text>Microsoft service tracks</Text>}>
      <p className="muted">
        <Text>
          Filled slots show services on the board. VP is awarded when placed.
          Draw bonuses repeat in Sync.
        </Text>
      </p>
      <div className="service-tracks">
        {services.map(([key, name]) => (
          <div className="service-track" key={key}>
            <h3>
              <GameIcon image={assets.serviceImage(name)} />
              <Text>{" " + name}</Text>
            </h3>
            <ol>
              {tracks[key].map(({ placed, points, draws }, index) => (
                <li
                  key={index}
                  className={placed ? "service-placed" : undefined}
                >
                  <span className="screen-reader">{`Slot ${index + 1} · ${placed ? "Placed" : "Available"}`}</span>
                  {placed && <span aria-hidden="true">✓</span>}
                  <span>{`+${points} VP`}</span>
                  {Boolean(draws) && <span>+1 draw</span>}
                </li>
              ))}
            </ol>
          </div>
        ))}
      </div>
    </Panel>
  );
}

function VirusGarden({
  view,
  showTarget = false,
}: {
  view: MatchView;
  showTarget?: boolean;
}) {
  if (!view.virusGarden) return null;
  const { hosts, points, targetSuit, exposed, matchingClearings } =
    view.virusGarden;
  return (
    <Panel heading={<Text>Virus garden</Text>}>
      {showTarget && (
        <dl className="player-summary virus-target">
          <dt>Target suit</dt>
          <dd>
            <SuitBadge suit={targetSuit} />
          </dd>
          <dt>Status</dt>
          <dd className="virus-target-status">
            {exposed ? "Exposed" : "Target"}
          </dd>
          <dt>Matching clearings</dt>
          <dd>{matchingClearings?.join(", ") || "None"}</dd>
        </dl>
      )}
      <div className="service-tracks virus-host-tracks">
        {suits.map((suit, index) => (
          <div className="service-track" key={suit}>
            <h3>
              <SuitBadge suit={suit} />
            </h3>
            <ol>
              {points.map((value, position) => (
                <li
                  key={position}
                  className={
                    position < hosts[index] ? "service-placed" : undefined
                  }
                >
                  <span className="screen-reader">
                    {position < hosts[index] ? "Host on map" : "In supply"}
                  </span>
                  <span>{value + " VP"}</span>
                </li>
              ))}
            </ol>
          </div>
        ))}
      </div>
    </Panel>
  );
}

export function Players({ view, player }: { view: MatchView; player: Player }) {
  const { assets } = useMatchUI();
  const statistics: [string, number | string | undefined][] = [
    ["Score", player.scoreRemoved ? "Marker removed" : player.score + " VP"],
    ["Cards in hand", player.handCount],
    ["Licenses in reserve", player.reserve],
    ["Processes in reserve", player.processReserve],
    ["Source cards", player.repoCount],
    ["Maintainers", player.maintainers],
    ["Samples", player.samples],
  ];
  return (
    <>
      <Panel
        heading={
          <span className={assets.factionClass(player) + " faction-detail-row"}>
            <FactionIcon player={player} />
            <Text>{assets.ownerName(player)}</Text>
            {player.profile && <ProfileInfo profile={player.profile} />}
            {" · Public information"}
          </span>
        }
      >
        <dl className="player-summary">
          {statistics
            .filter(([, value]) => value != null)
            .flatMap(([label, value]) => [
              <dt key={label}>{label}</dt>,
              <dd key={label + "-value"}>{value}</dd>,
            ])}
        </dl>
        {player.effects.length > 0 && (
          <details className="public-effects">
            <summary>Public effects · {player.effects.length}</summary>
            <div className="card-grid">
              {player.effects.map((card) => (
                <CardTile key={card.id} card={card} />
              ))}
            </div>
          </details>
        )}
      </Panel>
      {player.faction === "GNU" &&
        view.seat === player.seat &&
        view.sources && (
          <Panel heading="GNU Repo">
            {view.sources.length ? (
              <div className="card-grid">
                {view.sources.map((card) => (
                  <CardTile key={card.id} card={card} />
                ))}
              </div>
            ) : (
              <p>The Repo is empty.</p>
            )}
          </Panel>
        )}
      <ExpansionPanel view={view} player={player} />
      <WormPanel view={view} player={player} />
      {view.worms?.[player.seat - 1] && <SubroutineMarket view={view} />}
      {player.faction === "IBM" && <Queue view={view} />}
      {player.faction === "Virus" && <VirusGarden view={view} showTarget />}
      {player.faction === "Microsoft" && (
        <MicrosoftTracks tracks={view.microsoftTracks} />
      )}
    </>
  );
}

export function TurnSheet({
  view,
  player,
  choice,
  diagnostics,
}: {
  view: MatchView;
  player: Player;
  choice: ModuleChoice;
  diagnostics: boolean;
}) {
  const { assets } = useMatchUI();
  const { seat, faction } = player;
  const name = faction === "Worm 2" ? "Worm" : faction;
  const expansion = assets.expansionTurnPlans[faction];
  const plan: TurnPlan | undefined = expansion
    ? expansion.map((title) => [[null, title]])
    : assets.turnPlans[name];
  const overview =
    (expansion || faction === "SpaceX") && assets.expansionHelp[faction];
  const current =
    seat === view.active && !view.winner
      ? phases.indexOf(view.phase ?? "")
      : -1;
  const own = seat === view.seat;
  const note = assets.factionNotes[name];
  const response = view.response && (
    <p className="muted">
      <Text>
        {[
          view.response.node && `Clearing ${view.response.node}`,
          `${view.players[view.response.responder - 1].faction} responds`,
        ]
          .filter(Boolean)
          .join(" · ")}
      </Text>
    </p>
  );
  return (
    <>
      {plan ? (
        <Panel heading={<Text>{faction + " turn sheet"}</Text>}>
          {overview && (
            <p>
              <Text>{overview}</Text>
            </p>
          )}
          <div className="turn-sheet">
            {plan.map((steps, phase) => {
              const activeIndex =
                phase === current
                  ? steps.findIndex(([id]) => id && id === view.step)
                  : -1;
              return (
                <section
                  key={phase}
                  className={
                    phase === current
                      ? "sheet-phase active-sheet"
                      : "sheet-phase"
                  }
                >
                  <h3
                    aria-current={
                      phase === current && activeIndex < 0 ? "step" : undefined
                    }
                  >
                    <Text>{phases[phase]}</Text>
                  </h3>
                  <ol>
                    {steps.map(([key, title, kind, detail], index) => {
                      const active = index === activeIndex;
                      const passed =
                        phase < current ||
                        (phase === current && activeIndex > index);
                      const skipped =
                        passed &&
                        key !== null &&
                        view.skippedSteps?.includes(key);
                      const progress = active
                        ? view.response
                          ? "Waiting · " + view.response.step
                          : "Current"
                        : skipped
                          ? "Skipped"
                          : passed
                            ? kind === "Required" || kind === "Automatic"
                              ? "Complete"
                              : kind + " · Earlier"
                            : kind;
                      return (
                        <li
                          key={key ?? index}
                          className={
                            active
                              ? "sheet-current"
                              : passed
                                ? "sheet-past"
                                : undefined
                          }
                          aria-current={active ? "step" : undefined}
                        >
                          <div className="sheet-row">
                            <span>
                              <Text>{title}</Text>
                            </span>
                            {(kind || active) && progress && (
                              <small>
                                <Text>{progress}</Text>
                              </small>
                            )}
                            <Info title={title}>{detail}</Info>
                          </div>
                          {active && response}
                        </li>
                      );
                    })}
                  </ol>
                  {phase === current && activeIndex < 0 && response}
                </section>
              );
            })}
          </div>
        </Panel>
      ) : (
        <Panel heading="Turn sheet">
          <p>Available once this seat has a faction.</p>
        </Panel>
      )}
      {own && (
        <>
          <ExpansionPanel view={view} player={player} ownSheet />
          <WormPanel view={view} player={player} choice={choice} />
        </>
      )}
      {note && (
        <Panel heading={<Text>{faction}</Text>}>
          <p className="flavor">
            <Text>{note[0]}</Text>
          </p>
          <p>
            <Text>{note[1]}</Text>
          </p>
        </Panel>
      )}
      {own && faction === "Virus" && <VirusGarden view={view} />}
      {own && faction === "IBM" && <Queue view={view} />}
      {own && diagnostics && (
        <Panel heading="Faction state">
          <pre>{view.details && <Text>{view.details}</Text>}</pre>
        </Panel>
      )}
    </>
  );
}
