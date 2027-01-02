import { Fragment, useLayoutEffect, useRef, useState } from "react";
import { ActivitySummary, scoreboardImage } from "./activity-summary";
import { Button, FactionIcon, GameIcon, Text, useMatchUI } from "./components";
import { matchSections } from "./match-state";
import type { MatchSection } from "./match-state";
import type { MatchView } from "./view";

const phases = ["Init", "Run", "Sync"];

export interface FeedbackControls {
  notification: HTMLDetailsElement;
  audio: boolean;
  volume: number;
  motion: string;
  samples: [string, { label: string }][];
  toggleAudio: () => Promise<boolean>;
  setVolume: (volume: number) => void;
  setMotion: (motion: string) => void;
  sample: (id: string) => void;
}

interface HeaderTurn {
  turn: number;
  round: number;
  progress?: string;
  actionsSpent?: number;
  actionLimit?: number;
}

export interface MatchHeaderProps {
  view: MatchView & HeaderTurn;
  phone: boolean;
  phoneMenu: boolean;
  tab: MatchSection;
  homeUrl: string;
  embedded: boolean;
  seatNames?: readonly (string | undefined)[];
  scoreboardSharing?: {
    label: string;
    accessibleLabel: string;
    share: (image: Blob) => Promise<void>;
  };
  selectTab: (tab: MatchSection) => void;
  toggleMenu: () => void;
  feedback: FeedbackControls;
}

function Preferences({
  feedback,
  scoreboard,
}: {
  feedback: FeedbackControls;
  scoreboard?: {
    label: string;
    accessibleLabel: string;
    share: () => Promise<void>;
  };
}) {
  const { assets } = useMatchUI();
  const [open, setOpen] = useState(false);
  const [audio, setAudio] = useState(feedback.audio);
  const [volume, setVolume] = useState(Math.round(feedback.volume * 100));
  const [motion, setMotion] = useState(feedback.motion);
  const [sample, setSample] = useState("response");
  const [sharing, setSharing] = useState(false);
  const [shareError, setShareError] = useState("");
  const trigger = useRef<HTMLButtonElement>(null);
  const container = useRef<HTMLDivElement>(null);
  const { notification } = feedback;
  useLayoutEffect(() => {
    container.current?.firstElementChild?.after(notification);
    const close = () => {
      if (notification.open) setOpen(false);
    };
    notification.addEventListener("toggle", close);
    return () => {
      notification.removeEventListener("toggle", close);
      notification.remove();
    };
  }, [notification]);
  return (
    <div ref={container} className="feedback-tools">
      <button
        ref={trigger}
        type="button"
        id="match-settings"
        aria-label="Settings"
        aria-controls="match-feedback"
        aria-expanded={open}
        onClick={() => {
          if (!open) notification.open = false;
          setOpen(!open);
        }}
      >
        <GameIcon image={assets.uiImage("settings")} />
      </button>
      {scoreboard && (
        <Button
          disabled={sharing}
          aria-label={scoreboard.accessibleLabel}
          onClick={async () => {
            setSharing(true);
            setShareError("");
            try {
              await scoreboard.share();
            } catch {
              setShareError("Couldn’t share the scoreboard. Try again.");
            } finally {
              setSharing(false);
            }
          }}
        >
          {scoreboard.label}
        </Button>
      )}
      {shareError && (
        <span className="scoreboard-share-error" role="status">
          {shareError}
        </span>
      )}
      <section
        className="match-feedback"
        id="match-feedback"
        hidden={!open}
        aria-label="Game settings"
        onKeyDown={(event) => {
          if (event.key !== "Escape") return;
          setOpen(false);
          trigger.current?.focus({ preventScroll: true });
        }}
      >
        <h2>Feedback settings</h2>
        <Button
          id="sound-toggle"
          aria-label={audio ? "Mute game sounds" : "Enable game sounds"}
          aria-pressed={audio}
          onClick={async () => setAudio(await feedback.toggleAudio())}
        >
          {audio ? "Sound on" : "Sound muted"}
        </Button>
        <div className="choice-row">
          <label>
            <span>Effects volume</span>
            <input
              type="range"
              min={0}
              max={100}
              value={volume}
              onChange={(event) => {
                const value = Number(event.currentTarget.value);
                feedback.setVolume(value / 100);
                setVolume(value);
              }}
            />
          </label>
          <label>
            <span>Sound sample</span>
            <select
              aria-label="Sound sample"
              value={sample}
              onChange={(event) => setSample(event.currentTarget.value)}
            >
              {feedback.samples.map(([id, { label }]) => (
                <option value={id} key={id}>
                  {label}
                </option>
              ))}
            </select>
          </label>
          <Button disabled={!audio} onClick={() => feedback.sample(sample)}>
            Play sample
          </Button>
          <label>
            <span>Motion</span>
            <select
              aria-label="Motion"
              value={motion}
              onChange={(event) => {
                const value = event.currentTarget.value;
                feedback.setMotion(value);
                setMotion(value);
              }}
            >
              {[
                ["system", "System preference"],
                ["full", "Full motion"],
                ["reduced", "Reduced motion"],
              ].map(([value, text]) => (
                <option value={value} key={value}>
                  {text}
                </option>
              ))}
            </select>
          </label>
        </div>
      </section>
    </div>
  );
}

export function TurnProgress({ view }: { view: MatchView & HeaderTurn }) {
  const { assets } = useMatchUI();
  const active = view.players[view.active - 1];
  const step =
    view.phase &&
    assets.turnPlans[active.faction === "Worm 2" ? "Worm" : active.faction]?.[
      phases.indexOf(view.phase)
    ]?.find(([id]) => id === view.step)?.[1];
  const progress =
    view.progress ??
    (active.faction === "IBM" && view.ibm?.running
      ? view.response
        ? "Job resolving"
        : view.ibm.next
          ? "Next job · " + view.ibm.next
          : "Queue complete"
      : null);
  const label =
    active.faction === "Unassigned"
      ? "Seat " + active.seat
      : assets.ownerName(active);
  return (
    <section className="turn-strip" aria-label="Turn progress">
      {!view.turn ? (
        <div className="turn-head">
          <strong>Setup</strong>
        </div>
      ) : (
        <>
          <div className="turn-head">
            <strong className={assets.factionClass(active)}>
              <Text>{label}</Text>
            </strong>
            <span>{`Round ${view.round} · Turn ${view.turn}`}</span>
          </div>
          {view.phase && (
            <div className="phase-track">
              {phases.map((phase, index) => (
                <Fragment key={phase}>
                  {index !== 0 && (
                    <span className="phase-separator" aria-hidden="true">
                      ›
                    </span>
                  )}
                  <strong
                    className={`phase-keyword phase-${phase.toLowerCase()}${phase === view.phase ? " current-phase" : ""}`}
                    aria-current={phase === view.phase ? "step" : undefined}
                  >
                    {phase}
                  </strong>
                </Fragment>
              ))}
            </div>
          )}
          {(progress || step) && (
            <small className="muted">
              <Text>{progress ?? step ?? ""}</Text>
            </small>
          )}
          {active.faction === "Microsoft" && view.phase === "Run" && (
            <small className="muted">{`Actions ${view.actionsSpent}/${view.actionLimit}`}</small>
          )}
        </>
      )}
    </section>
  );
}

export function MatchHeader({
  view,
  phone,
  phoneMenu,
  tab,
  homeUrl,
  embedded,
  seatNames,
  scoreboardSharing,
  selectTab,
  toggleMenu,
  feedback,
}: MatchHeaderProps) {
  const { assets } = useMatchUI();
  const nav = useRef<HTMLElement>(null);
  const summary = useRef<HTMLElement>(null);
  const viewer = view.players[view.seat - 1];
  const standardTabs = matchSections.filter((section) => section !== "Actions");
  const sections: readonly MatchSection[] = phone
    ? ["Actions", ...standardTabs]
    : standardTabs;
  const title = (section: MatchSection) =>
    section === "Faction" ? "Turn sheet" : section;
  return (
    <>
      <div className="match-chrome">
        <a
          className="match-home"
          href={homeUrl}
          aria-label={embedded ? "My rooms" : "Home"}
        >
          <img src="/assets/icons/ui/sudo.svg" alt="" width={32} height={32} />
        </a>
        {phone && (
          <>
            <Button
              id="phone-menu"
              aria-label={"Match menu · " + tab}
              aria-expanded={phoneMenu}
              onClick={toggleMenu}
            >
              <GameIcon image={assets.uiImage("menu")} />
              {title(tab)}
            </Button>
            <span
              className={"match-viewer " + assets.factionClass(viewer)}
              aria-label={
                viewer.faction === "Unassigned"
                  ? "Seat " + viewer.seat
                  : viewer.faction
              }
              role="img"
            >
              <FactionIcon player={viewer} />
            </span>
          </>
        )}
        <ul
          className="match-scores"
          aria-label="Scores"
          data-player-count={view.players.length}
        >
          {view.players.map((player) => (
            <li key={player.seat} className={assets.factionClass(player)}>
              <FactionIcon player={player} />
              <Text>
                {" " +
                  (player.faction === "Unassigned"
                    ? "Seat " + player.seat
                    : player.faction)}
              </Text>
              {player.seat === view.seat ? " · You" : ""}
              {" · " +
                (player.scoreRemoved ? "Marker removed" : player.score + " VP")}
            </li>
          ))}
        </ul>
        <Preferences
          feedback={feedback}
          scoreboard={
            scoreboardSharing && {
              ...scoreboardSharing,
              async share() {
                if (!summary.current) return;
                await scoreboardSharing.share(
                  await scoreboardImage(summary.current),
                );
              },
            }
          }
        />
      </div>
      {phone && tab !== "Actions" && <TurnProgress view={view} />}
      <nav
        ref={nav}
        className="match-tabs"
        role="tablist"
        aria-label="Match sections"
        hidden={phone && !phoneMenu}
        onKeyDown={(event) => {
          if (event.key === "Escape" && phone) {
            selectTab(tab);
            return;
          }
          if (!["ArrowLeft", "ArrowRight", "Home", "End"].includes(event.key))
            return;
          const target = event.target as HTMLElement;
          const index = sections.indexOf(
            (target.dataset.tab ?? tab) as MatchSection,
          );
          const next =
            event.key === "Home"
              ? 0
              : event.key === "End"
                ? sections.length - 1
                : (index +
                    (event.key === "ArrowRight" ? 1 : -1) +
                    sections.length) %
                  sections.length;
          event.preventDefault();
          if (phone)
            nav.current
              ?.querySelector<HTMLButtonElement>(
                `[data-tab="${sections[next]}"]`,
              )
              ?.focus({ preventScroll: true });
          else selectTab(sections[next]);
        }}
      >
        {sections.map((name) => (
          <Button
            key={name}
            id={`match-tab-${name}`}
            role="tab"
            data-tab={name}
            aria-selected={tab === name}
            aria-controls="match-panel"
            tabIndex={tab === name ? 0 : -1}
            onClick={() => selectTab(name)}
          >
            {title(name)}
          </Button>
        ))}
      </nav>
      {embedded && (
        <ActivitySummary
          summaryRef={summary}
          progress={view.turn ? `Turn ${view.turn}` : "Setup · Turn 0"}
          players={view.players.map((player) => ({
            seat: player.seat,
            faction:
              player.faction === "Unassigned"
                ? "Pending draft"
                : player.faction,
            factionClass: assets.factionClass(player),
            name: seatNames?.[player.seat - 1] ?? `Seat ${player.seat}`,
            score: player.scoreRemoved ? null : player.score,
          }))}
        />
      )}
    </>
  );
}
