import { useEffect, useRef, useState } from "react";
import { createRoot } from "react-dom/client";
import { ActivitySummary } from "./activity-summary";
import type { Lobby as LobbyData } from "./protocol";

type Configuration = NonNullable<LobbyData["config"]>;
type Faction = readonly [
  id: string,
  name: string,
  reach: number,
  militant?: boolean,
];
type SelectOption = readonly [value: string | number, label: string];

export interface LobbyRules {
  roster: Faction[];
  packs: SelectOption[];
  modes: readonly (readonly [id: string, name: string, help: string])[];
  hasAttPack: (pack: string) => boolean;
  isMilitant: (id: string) => boolean;
  rosterError: (config: Configuration) => string | null;
}

interface LobbyControls {
  room: string;
  activity: boolean;
  discordInvite: (() => Promise<unknown>) | null;
  update: (operation: string, body: unknown) => Promise<boolean | undefined>;
  rules: LobbyRules;
}

const titleCase = (text: string) => text[0].toUpperCase() + text.slice(1);
const pair = (value: string): SelectOption => [value, titleCase(value)];

function Field({
  label,
  name,
  options,
  value,
  change,
  disabled,
}: {
  label: string;
  name: string;
  options: readonly SelectOption[];
  value: string | number;
  change: (value: string) => void;
  disabled?: boolean;
}) {
  return (
    <label>
      <span>{label}</span>
      <select
        name={name}
        value={value}
        disabled={disabled}
        onChange={(event) => change(event.currentTarget.value)}
      >
        {options.map(([value, text]) => (
          <option key={value} value={value}>
            {text}
          </option>
        ))}
      </select>
    </label>
  );
}

function Setup({
  config,
  controls,
}: {
  config: Configuration;
  controls: LobbyControls;
}) {
  const { rules, update } = controls;
  const [options, setOptions] = useState({
    ...config,
    wormPack: config.wormPack ?? "base",
    overlays: config.overlays ?? 0,
    relocateLandmark: config.relocateLandmark ?? false,
    asynchronous: config.asynchronous ?? false,
  });
  const [fixed, setFixed] = useState(
    config.setup === "draft" ? [] : config.factions,
  );
  const [pool, setPool] = useState(
    config.setup === "draft"
      ? config.factions
      : rules.roster.slice(0, 6).map(([id]) => id),
  );
  const isDraft = options.setup === "draft";
  const available = rules.roster.filter(
    ([id]) =>
      (id !== "worm-two" || rules.hasAttPack(options.wormPack)) &&
      (!isDraft || options.players !== 2 || rules.isMilitant(id)),
  );
  const slots = Array.from({ length: options.players }, (_, index) =>
    available.some(([id]) => id === fixed[index])
      ? fixed[index]
      : available[index][0],
  );
  const drafts = available
    .filter(([id]) => pool.includes(id))
    .map(([id]) => id);
  const picked = isDraft ? drafts : slots;
  const out = options.map === "outage";
  const relocate = Boolean(
    options.landmarks && ["firewall", "switchboard"].includes(options.map),
  );
  const submission: Configuration = {
    ...options,
    overlays: out ? options.overlays : 0,
    relocateLandmark: relocate && options.relocateLandmark,
    factions: picked,
  };
  const error = rules.rosterError(submission);
  const fallback = Boolean(error && isDraft && options.players === 2);
  const change = (part: Partial<typeof options>) => {
    if (isDraft) setPool(drafts);
    else setFixed(slots);
    setOptions({ ...options, ...part });
  };
  const reach = error
    ? error + (fallback ? " You can save a Standard match instead." : "")
    : isDraft
      ? `Reach depends on the factions drafted. Recommended ${{ 2: 17, 3: 18, 4: 21 }[options.players]} or more.`
      : `Lineup Reach ${picked.reduce((sum, id) => sum + (available.find(([faction]) => faction === id)?.[2] ?? 0), 0)}. Recommended ${{ 2: 17, 3: 18, 4: 21 }[options.players]} or more.`;
  const overlay = (bit: number, value: string) =>
    setOptions({
      ...options,
      overlays: (options.overlays & ~bit) | Number(value),
    });
  return (
    <form
      onSubmit={(event) => {
        event.preventDefault();
        if (!error) void update("configure", submission);
      }}
    >
      <div className="fields">
        <Field
          label="Players"
          name="players"
          options={[2, 3, 4].map((value) => [value, `${value} players`])}
          value={options.players}
          change={(value) => change({ players: Number(value) })}
        />
        <Field
          label="Map"
          name="map"
          options={[
            "campus",
            "backbone",
            "switchboard",
            "firewall",
            "outage",
            "partition",
          ].map(pair)}
          value={options.map}
          change={(map) => setOptions({ ...options, map })}
        />
        <Field
          label="Deck"
          name="deck"
          options={["base", "extensions", "automation"].map(pair)}
          value={options.deck}
          change={(deck) => setOptions({ ...options, deck })}
        />
        <Field
          label="Setup"
          name="setup"
          options={rules.modes.map(([id, label]) => [id, label])}
          value={options.setup}
          change={(setup) =>
            change({
              setup,
              landmarks: setup === "standard" ? 0 : options.landmarks,
            })
          }
        />
        <Field
          label="Landmarks"
          name="landmarks"
          options={[0, 1, 2].map((value) => [value, String(value)])}
          value={options.landmarks}
          change={(value) =>
            setOptions({ ...options, landmarks: Number(value) })
          }
          disabled={options.setup === "standard"}
        />
        <Field
          label="Worm pack"
          name="wormPack"
          options={rules.packs}
          value={options.wormPack}
          change={(wormPack) => change({ wormPack })}
        />
      </div>
      <label data-async-option="">
        <input
          name="asynchronous"
          type="checkbox"
          checked={options.asynchronous}
          onChange={(event) =>
            setOptions({
              ...options,
              asynchronous: event.currentTarget.checked,
            })
          }
        />
        Asynchronous play
        <small>
          Automatically pass battle prompts when no Interrupt can be played.
        </small>
      </label>
      <p>{rules.modes.find(([id]) => id === options.setup)?.[2]}</p>
      <label hidden={!relocate}>
        <span>Include the printed Relay or Shuttle in the landmark draw</span>
        <input
          type="checkbox"
          name="relocateLandmark"
          checked={options.relocateLandmark}
          disabled={!relocate}
          onChange={(event) =>
            setOptions({
              ...options,
              relocateLandmark: event.currentTarget.checked,
            })
          }
        />
      </label>
      <fieldset hidden={!out}>
        <legend>Outage overlays</legend>
        <Field
          label="Brown square"
          name="brown"
          options={[
            [0, "10"],
            [1, "11"],
          ]}
          value={options.overlays & 1}
          change={(value) => overlay(1, value)}
        />
        <Field
          label="Dark green circle"
          name="darkGreen"
          options={[
            [0, "6"],
            [2, "8"],
          ]}
          value={options.overlays & 2}
          change={(value) => overlay(2, value)}
        />
        <Field
          label="Light green triangle"
          name="lightGreen"
          options={[
            [0, "12"],
            [4, "13"],
          ]}
          value={options.overlays & 4}
          change={(value) => overlay(4, value)}
        />
      </fieldset>
      <fieldset>
        <legend>{isDraft ? "Eligible factions" : "Faction lineup"}</legend>
        {isDraft
          ? available.map(([id, label]) => (
              <label key={id}>
                <span>{label}</span>
                <input
                  type="checkbox"
                  name="eligible"
                  value={id}
                  checked={drafts.includes(id)}
                  onChange={(event) =>
                    setPool(
                      event.currentTarget.checked
                        ? [...drafts, id]
                        : drafts.filter((value) => value !== id),
                    )
                  }
                />
              </label>
            ))
          : slots.map((value, index) => (
              <Field
                key={index}
                label={"Seat " + (index + 1)}
                name="faction"
                options={available.map(([id, label, reach]) => [
                  id,
                  label + " · Reach " + reach,
                ])}
                value={value}
                change={(newValue) =>
                  setFixed(
                    slots.map((value, item) =>
                      item === index ? newValue : value,
                    ),
                  )
                }
              />
            ))}
      </fieldset>
      <p role="status">{reach}</p>
      <button disabled={Boolean(error)}>Save settings</button>
      <button
        type="button"
        hidden={!fallback}
        onClick={() => {
          const picks = picked.filter(rules.isMilitant);
          void update("configure", {
            ...submission,
            setup: "standard",
            landmarks: 0,
            relocateLandmark: false,
            factions: picks.length === 2 ? picks : ["microsoft", "ibm"],
          });
        }}
      >
        Save with Standard Setup
      </button>
    </form>
  );
}

function RoomLobby({
  lobby,
  controls,
}: {
  lobby: LobbyData;
  controls: LobbyControls;
}) {
  const { config, seats, seat, host } = lobby;
  const [copy, setCopy] = useState("");
  const [inviting, setInviting] = useState(false);
  const timer = useRef<ReturnType<typeof setTimeout> | undefined>(undefined);
  useEffect(() => () => clearTimeout(timer.current), []);
  const showCopy = (text: string) => {
    clearTimeout(timer.current);
    setCopy(text);
    timer.current = setTimeout(() => setCopy(""), 3000);
  };
  if (!config || !seats) return null;
  const key = JSON.stringify(config);
  return (
    <>
      {controls.activity && (
        <ActivitySummary
          progress="Lobby · Turn 0"
          players={seats.map((entry, index) => ({
            seat: index + 1,
            faction:
              config.setup === "draft"
                ? "Pending draft"
                : (controls.rules.roster.find(
                    ([id]) => id === config.factions[index],
                  )?.[1] ?? "Unassigned"),
            name:
              entry.name ?? (entry.claimed ? `Seat ${index + 1}` : "Open seat"),
            score: 0,
          }))}
        />
      )}
      <section className="panel">
        <h2>Room lobby</h2>
        <p>{`${titleCase(config.map)} · ${titleCase(config.deck)} deck · ${controls.rules.modes.find(([id]) => id === config.setup)?.[1]} setup`}</p>
        {config.asynchronous && <p>Asynchronous play</p>}
        <ol>
          {seats.map((entry, index) => (
            <li key={index}>
              {`Seat ${index + 1}${config.setup === "draft" ? "" : " · " + controls.rules.roster.find(([id]) => id === config.factions[index])?.[1]} · ${entry.ready ? "Ready" : entry.claimed ? "Claimed" : "Open"} `}
              {entry.name && (
                <bdi className="seat-name">{` · ${entry.name}`}</bdi>
              )}
              {seat === index + 1 && <span className="seat-you">You</span>}
              {!seat && !entry.claimed && !lobby.started && (
                <button
                  type="button"
                  onClick={() =>
                    void controls.update("join", { seat: index + 1 })
                  }
                >{`Claim seat ${index + 1}`}</button>
              )}
            </li>
          ))}
        </ol>
        {!seat && !lobby.started && seats.every((entry) => entry.claimed) && (
          <p>This room is full.</p>
        )}
        {!seat && lobby.started && (
          <p>
            {controls.activity
              ? "This match has started. Go to My rooms to resume a match you joined."
              : "This match has started. Reopen the invite in your guest browser or sign in to a linked account."}
          </p>
        )}
        {Boolean(seat) && (
          <button
            type="button"
            disabled={lobby.started}
            onClick={() =>
              void controls.update("ready", { ready: !seats[seat - 1].ready })
            }
          >
            {seats[seat - 1].ready ? "Stop being ready" : "Ready"}
          </button>
        )}
        {host && (
          <button
            type="button"
            className="primary"
            disabled={!seats.every((entry) => entry.ready)}
            onClick={() => void controls.update("start", {})}
          >
            Start match
          </button>
        )}
        {controls.discordInvite && (
          <button
            type="button"
            disabled={inviting}
            onClick={async () => {
              setInviting(true);
              try {
                await controls.discordInvite?.();
              } catch {
                showCopy(
                  "Discord couldn’t open the invite. You can share the room code.",
                );
              } finally {
                setInviting(false);
              }
            }}
          >
            Invite in Discord
          </button>
        )}
        <span className="copy-invite-control">
          <button
            type="button"
            onClick={async () => {
              try {
                await navigator.clipboard.writeText(
                  controls.activity ? controls.room : location.href,
                );
                showCopy(
                  controls.activity ? "Room code copied" : "Invite copied",
                );
              } catch {
                showCopy(
                  controls.activity
                    ? `Room code ${controls.room}`
                    : "Copy the invite from the address bar",
                );
              }
            }}
          >
            {controls.activity ? "Copy room code" : "Copy invite"}
          </button>
          <span className="copy-invite-feedback" role="status">
            {copy}
          </span>
        </span>
      </section>
      {host && !lobby.started && (
        <section className="panel" data-settings={key} key={key}>
          <h2>Match settings</h2>
          <Setup config={config} controls={controls} />
        </section>
      )}
    </>
  );
}

export function mountLobby(container: HTMLElement, controls: LobbyControls) {
  const root = createRoot(container);
  return {
    render(lobby: LobbyData) {
      root.render(<RoomLobby lobby={lobby} controls={controls} />);
    },
    unmount() {
      root.unmount();
    },
  };
}
