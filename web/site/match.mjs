import {
  moduleRules,
  profileInfo,
  subroutineMarket,
  wormHelp,
  wormName,
  wormPanel,
} from "./worms.mjs";
import { actionNames } from "./action-names.mjs";
import { activityClientId } from "./api.mjs";
import { activityHref } from "./activity.mjs";
import { awsSetupDistribution } from "./setup.mjs";
import {
  feedbackSettings,
  highlightResult,
  animateResult,
  abendNotice,
  resultCue,
} from "./results.mjs";
import {
  expansionActions,
  expansionHelp,
  expansionOptionHelp,
  expansionPanel,
  expansionTurnSheet,
} from "./expansions.mjs";
import { soundMixer } from "./cues.mjs";
import { currentStep, info, operatorCards, turnSheet } from "./turn.mjs";
import { button, element as h, field, panel, titleCase } from "./ui.mjs";
import {
  cardRule,
  cardTile,
  factionGuide,
  rules,
  suitClass,
  suitBadge,
} from "./rules.mjs";
import { decorateMatchText, mapPanel } from "./board.mjs";
import {
  factionClass,
  factionIcon,
  factionTone,
  moduleIcon,
  serviceIcon,
  suitIcons,
  uiIcon,
} from "./assets/icons.mjs";
import { cues } from "./assets/sound.mjs";

const tabs = ["Board", "Faction", "Hand", "Players", "Modules", "Log", "Help"];
const names = {
  march: "March",
  job: "Run IBM job",
  submit: "Queue a job",
  keep: "Keep three",
  "setup-gnu": "Place GNU",
  "setup-microsoft": "Place Microsoft",
  "setup-ibm": "Place IBM",
  "setup-virus": "Place Virus",
  "setup-worm": "Place Worm",
  "setup-aws": "Place AWS",
  "setup-att": "Place AT&T",
  "setup-botnet": "Place Botnet",
  "setup-swarm": "Place AI Swarm",
  "setup-scale": "Place Scale AI",
  "setup-spacex": "Place SpaceX",
  "setup-crowdstrike": "Place CrowdStrike",
  "setup-bears": "Place Dancing Bears",
  "worm-damage": "Choose module damage",
  "worm-battle": "Battle ability",
  host: "Abandoned host",
  "aws-service": "Managed service",
  "aws-outage": "Service outage",
  "buy-att": "Buy AT&T service",
  "support-losses": "Choose defense losses",
  "fault-tolerance": "Fault Tolerance",
  "open-access": "Open access",
  "bears-battle": "Cell ability",
  "black-market": "Black Market",
  "network-hub": "Network Hub",
  "peering-hub": "Peering Hub",
  "storage-hub": "Storage Hub",
  use: "Use an effect",
  "gnu-order": "GNU order",
  "trim-worm": "Trim inventory",
};
const label = (command) =>
  names[command] ??
  expansionActions[command]?.[0] ??
  titleCase(command.replaceAll("-", " "));
const simple = new Set([
  "end",
  "pass",
  "draw",
  "setup-gnu",
  "scan",
  "steal",
  "retry-attack",
  "storage-hub",
]);
function continueLabel(view, localCompile) {
  if (localCompile) return "Pass compile";
  const next = view.commands
    .split(/\n|\s+\|\s+/)
    .map((prompt) => prompt.trim())
    .find((prompt) => prompt.startsWith("end to "));
  if (next) return titleCase(next.slice("end to ".length));
  const faction = view.players[view.active - 1].faction;
  if (view.phase === "Run" && faction === "IBM" && view.ibm?.running)
    return "Finish queue";
  if (view.phase === "Run" && faction === "AWS" && view.aws?.step === 0)
    return "Advance to Managed Services";
  if (view.phase === "Run" && faction === "Microsoft") return "Finish Run";
  return view.phase ? "Continue " + view.phase : "Continue";
}

function actionDescription(command, view, localCompile) {
  if (command === "open-link")
    return "Spend a card to open a closed Firewall route and score one point.";
  if (command === "place-landmark") return rules[view.landmarkSetup?.name];
  if (command === "end") {
    if (localCompile) return "Skip optional compilation and start Run Jobs.";
    if (
      view.phase === "Run" &&
      view.ibm?.running &&
      view.players[view.active - 1].faction === "IBM"
    )
      return "Finish the queue and enter Sync.";
    if (
      view.phase === "Run" &&
      view.players[view.active - 1].faction === "Microsoft"
    )
      return "End Run and enter Sync.";
    return null;
  }
  if (command === "job" && view.ibm?.next)
    return `Resolve a queued ${view.ibm.next} job.`;
  return (
    wormHelp[
      command === "worm-battle" ? view.response?.step : label(command)
    ] ??
    expansionActions[command]?.[1] ??
    expansionHelp[label(command)] ??
    rules[label(command)]
  );
}

const phases = ["Init", "Run", "Sync"];
const diagnostics = new URLSearchParams(location.search).get("debug") === "1";

const microsoftServices = {
  license: "License Generator",
  server: "Build Server",
  update: "Deployment Server",
};
const serviceRoles = {
  license: "Produces licenses in Init",
  server: "Compiles cards in Run",
  update: "Recruits processes with Roll Out",
};
const draftTerms = {
  "Mainframe corner": "Mainframe",
  "Mainframe clearing": "Mainframe",
  "License Generator clearing": "License Generator",
  "Deployment Server clearing": "Deployment Server",
  "Host corner": "Infected Host",
};

function licenseCount(count) {
  return count + (count === 1 ? " license" : " licenses");
}

function draftPanel(title, ...children) {
  const footer = children.pop();
  return h(
    "section",
    { class: "panel decision-grid" },
    h("div", { class: "decision-content" }, h("h2", {}, title), children),
    footer,
  );
}

function nameLogActors(text, view, started = false) {
  return text
    .split("\n")
    .map((line) => {
      if (line.includes(" began a turn.")) started = true;
      if (!started) return line;
      return line.replace(/\bseat ([1-4])\b/gi, (label, seat) => {
        const player = view.players[Number(seat) - 1];
        return player?.faction && player.faction !== "Unassigned"
          ? wormName(player)
          : label;
      });
    })
    .join("\n");
}

function resultText(result, view) {
  return nameLogActors(result.text, view, result.frame > view.firstTurnFrame);
}

function history(view) {
  const lines = nameLogActors(view.log.trim(), view)
    .split("\n")
    .filter(Boolean);
  const groups = [];
  for (const line of lines) {
    if (/began a turn\./.test(line) || !groups.length) groups.push([]);
    groups.at(-1).push(line);
  }
  const initialTurn = groups[0]?.[0]?.includes("began a turn") ? 1 : 0;
  return panel(
    "Your log",
    ...(groups.length
      ? groups.map((group, index) =>
          h(
            "details",
            { open: index === groups.length - 1 },
            h(
              "summary",
              {},
              /began a turn\./.test(group[0])
                ? `Turn ${index + initialTurn} · ${group[0]}`
                : "Setup",
            ),
            h(
              "ol",
              { class: "log-list" },
              group.map((line) => h("li", {}, line)),
            ),
          ),
        )
      : [h("p", {}, "No events yet.")]),
  );
}

function playerName(view, seat) {
  const player = view.players[seat - 1];
  return player?.faction && player.faction !== "Unassigned"
    ? wormName(player)
    : "Seat " + seat;
}

function setupProgress(view) {
  if (view.landmarkSetup)
    return h("p", {}, [
      playerName(view, view.landmarkSetup.seat),
      " · ",
      view.landmarkSetup.name,
    ]);

  if (view.keepReady)
    return h(
      "section",
      { "aria-label": "Starting hands" },
      h("p", {}, "Keep three starting cards. Each hand stays private."),
      h(
        "ul",
        {},
        view.players.map(({ seat }, index) =>
          h(
            "li",
            {},
            playerName(view, seat) +
              (view.keepReady[index] ? " · Ready" : " · Choosing"),
          ),
        ),
      ),
    );
  if (!view.draftOrder) return null;
  const progress = view.draftOrder.map((seat) => {
    const player = view.players[seat - 1];
    const status =
      seat === view.draftSeat
        ? view.draftPlacement
          ? "Placing"
          : "Choosing"
        : player.faction !== "Unassigned"
          ? "Placed"
          : "Waiting";
    return h(
      "li",
      { "aria-current": seat === view.draftSeat ? "step" : null },
      playerName(view, seat) + " · " + status,
    );
  });
  const cards = view.draftPlacement ? [view.draftPlacement] : view.draft;
  return h(
    "section",
    { "aria-label": "Advanced draft" },
    h("ol", {}, progress),
    h(
      "ul",
      {},
      cards.map(({ faction, profile, cells = [], locked }) =>
        h(
          "li",
          {},
          [faction, profile, ...cells, locked ? "Locked" : null]
            .filter(Boolean)
            .join(" · "),
          profile
            ? profileInfo(
                profile,
                view.wormCatalog.find(({ name }) => name === profile).modules,
              )
            : null,
        ),
      ),
    ),
  );
}

function turnProgress(view) {
  if (!view.turn)
    return h(
      "section",
      { class: "turn-strip", "aria-label": "Turn progress" },
      h("div", { class: "turn-head" }, h("strong", {}, "Setup")),
    );
  const active = view.players[view.active - 1];
  const progress =
    view.progress ??
    (active.faction === "IBM" && view.ibm?.running
      ? view.response
        ? "Job resolving"
        : view.ibm.next
          ? "Next job · " + view.ibm.next
          : "Queue complete"
      : null);
  return h(
    "section",
    { class: "turn-strip", "aria-label": "Turn progress" },
    h(
      "div",
      { class: "turn-head" },
      h(
        "strong",
        { class: factionClass(active) },
        playerName(view, active.seat),
      ),
      h("span", {}, `Round ${view.round} · Turn ${view.turn}`),
    ),
    view.phase
      ? h(
          "div",
          { class: "phase-track" },
          phases.flatMap((phase, index) => [
            index
              ? h(
                  "span",
                  { class: "phase-separator", "aria-hidden": "true" },
                  "›",
                )
              : null,
            h(
              "strong",
              {
                class: `phase-keyword phase-${phase.toLowerCase()}${phase === view.phase ? " current-phase" : ""}`,
                "aria-current": phase === view.phase ? "step" : null,
              },
              phase,
            ),
          ]),
        )
      : null,
    progress || currentStep(view)
      ? h("small", { class: "muted" }, progress ?? currentStep(view))
      : null,
    active.faction === "Microsoft" && view.phase === "Run"
      ? h(
          "small",
          { class: "muted" },
          `Actions ${view.actionsSpent}/${view.actionLimit}`,
        )
      : null,
  );
}

function scores(view) {
  return h(
    "ul",
    { class: "match-scores", "aria-label": "Scores", "data-player-count": view.players.length },
    view.players.map((player) =>
      h(
        "li",
        { class: factionClass(player) },
        factionIcon(player.seat, player.faction),
        " " +
          (player.faction === "Unassigned"
            ? "Seat " + player.seat
            : player.faction),
        player.seat === view.seat ? " · You" : "",
        " · " + (player.scoreRemoved ? "Marker removed" : player.score + " VP"),
      ),
    ),
  );
}

function queuePanel(view) {
  const queue = view.ibm;
  if (!queue) return null;
  const columns = ["Recruit", "Move", "Battle", "Build"];
  const active = view.players[view.active - 1].faction === "IBM";
  const pending = active && view.response && queue.lastColumn;
  return panel(
    "IBM job queue",
    pending
      ? null
      : h(
          "p",
          { class: "muted" },
          queue.running
            ? queue.next
              ? "Next column · " + titleCase(queue.next)
              : "Queue complete"
            : "Jobs execute in column order during Run.",
        ),
    h(
      "div",
      { class: "queue-columns" },
      columns.map((column) =>
        h(
          "section",
          {
            class: `job-column${active && queue.next?.toLowerCase() === column.toLowerCase() ? " next-job" : ""}`,
          },
          h("h3", {}, column),
          h(
            "ol",
            {},
            queue.jobs
              .filter(
                (job) => job.column.toLowerCase() === column.toLowerCase(),
              )
              .map((job) => {
                const resolving =
                  pending &&
                  queue.lastColumn.toLowerCase() === column.toLowerCase() &&
                  queue.lastIndex === job.index;
                return h(
                  "li",
                  {
                    class:
                      suitClass(job.suit) + (resolving ? " resolving-job" : ""),
                  },
                  h("span", { class: "job-number" }, job.index),
                  h(
                    "span",
                    {
                      class: "job-suit",
                      "aria-label": job.suit,
                      role: "img",
                      title: job.suit,
                    },
                    suitIcons[job.suit] ?? "◇",
                  ),
                  h(
                    "span",
                    { class: "job-status" },
                    resolving
                      ? "Resolving"
                      : job.done
                        ? [
                            h("span", { "aria-hidden": "true" }, "✓"),
                            h("span", { class: "screen-reader" }, "Complete"),
                          ]
                        : "Queued",
                  ),
                );
              }),
          ),
        ),
      ),
    ),
  );
}

function microsoftTracks(tracks) {
  if (!tracks) return null;
  return panel(
    "Microsoft service tracks",
    h(
      "p",
      { class: "muted" },
      "Filled slots show services on the board. VP is awarded when placed. Draw bonuses repeat in Sync.",
    ),
    h(
      "div",
      { class: "service-tracks" },
      Object.entries(microsoftServices).map(([key, name]) =>
        h(
          "div",
          { class: "service-track" },
          h("h3", {}, serviceIcon(name), " " + name),
          h(
            "ol",
            {},
            tracks[key].map(({ placed, points, draws }, index) =>
              h(
                "li",
                { class: placed ? "service-placed" : null },
                h(
                  "span",
                  { class: "screen-reader" },
                  `Slot ${index + 1} · ${placed ? "Placed" : "Available"}`,
                ),
                placed ? h("span", { "aria-hidden": "true" }, "✓") : null,
                h("span", {}, `+${points} VP`),
                draws ? h("span", {}, "+1 draw") : null,
              ),
            ),
          ),
        ),
      ),
    ),
  );
}

function moduleMarket(view) {
  if (!view.moduleMarket) return null;
  const copies = [];
  const starters = [];
  for (const { name, available, owners } of view.moduleMarket) {
    for (let index = 0; index < available; index++)
      copies.push({ name, location: "Available to compile" });
    for (const [index, count] of owners.entries()) {
      for (let copy = 0; copy < count; copy++)
        copies.push({ name, owner: view.players[index], location: "Compiled" });
    }
  }
  for (const [index, player] of view.players.entries()) {
    for (const module of view.worms?.[index]?.modules ?? []) {
      const group = module.starting ? starters : copies;
      group.push({
        name: module.name,
        owner: player,
        location: module.starting ? "Worm starting module" : "Worm modules",
        state: module.damaged ? "Damaged" : module.ready ? "Ready" : "Exhausted",
      });
    }
    if (player.faction === "AI Swarm" && view.swarm) {
      for (const track of ["command", "capacity"])
        for (const name of view.swarm[track])
          copies.push({ name, owner: player, location: titleCase(track) + " rack" });
    }
    if (player.faction === "Dancing Bears" && view.bears) {
      for (const module of view.bears.arsenal)
        copies.push({
          name: module.name,
          owner: player,
          location: "Arsenal",
          state: module.ready ? "Ready" : "Exhausted",
        });
    }
  }
  const tiles = (items) =>
    h("ul", { class: "module-grid" }, items.map(({ name, owner, location, state }) =>
      h(
        "li",
        {
          class: "module-tile" + (owner ? " " + factionClass(owner) : ""),
          "data-module": name,
          "data-owner": owner?.faction,
        },
        h("div", { class: "module-tile-face" },
          moduleIcon(name),
          info(name, h("div", {},
            h("p", {}, moduleRules[name]),
            h("dl", { class: "player-summary" },
              h("dt", {}, "Owner"), h("dd", {}, owner ? wormName(owner) : "Unclaimed"),
              h("dt", {}, "Location"), h("dd", {}, location),
              state ? [h("dt", {}, "State"), h("dd", {}, state)] : null,
            ),
          )),
        ),
        h("span", { class: "screen-reader" }, name + " · " + (owner?.faction ?? location)),
        owner ? factionIcon(owner.seat, owner.faction) : null,
      ),
    ));
  return panel(
    "Modules",
    copies.length ? tiles(copies) : h("p", { class: "muted" }, "No modules in play."),
    starters.length ? h("section", {}, h("h3", {}, "Worm starting modules"), tiles(starters)) : null,
  );
}

function virusGarden(view, showTarget = false) {
  if (!view.virusGarden) return null;
  const { hosts, points, targetSuit, exposed, matchingClearings } = view.virusGarden;
  return panel("Virus garden",
    showTarget ? h(
      "dl",
      { class: "player-summary virus-target" },
      h("dt", {}, "Target suit"),
      h("dd", {}, suitBadge(targetSuit)),
      h("dt", {}, "Status"),
      h("dd", {}, exposed ? "Exposed" : "Target"),
      h("dt", {}, "Matching clearings"),
      h("dd", {}, matchingClearings?.join(", ") || "None"),
    ) : null,
    h("div", { class: "service-tracks" },
      ["Compute", "Storage", "Network"].map((suit, index) =>
        h("div", { class: "service-track" },
          h("h3", {}, suitBadge(suit)),
          h("ol", {}, points.map((value, position) =>
            h("li", { class: position < hosts[index] ? "service-placed" : null },
              h("span", { class: "screen-reader" }, position < hosts[index] ? "Host on map" : "In supply"),
              h("span", {}, value + " VP"),
            ),
          )),
        ),
      ),
    ),
  );
}

function factionTabs(view, group, seat, choose, content) {
  const id = `faction-${group}`;
  const label = group === "players" ? "Public information by faction" : "Turn sheets by faction";
  return h("div", { class: "faction-browser" },
    h("div", {
      class: "faction-tabs",
      role: "tablist",
      "aria-label": label,
      onkeydown: (event) => {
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
      },
    }, view.players.map((player) =>
      button(
        [factionIcon(player.seat, player.faction), playerName(view, player.seat)],
        () => choose(player.seat),
        {
          id: `${id}-${player.seat}`,
          class: factionClass(player),
          role: "tab",
          "data-rival": group === "players" ? player.seat : null,
          "aria-controls": `${id}-panel`,
          "aria-selected": String(seat === player.seat),
          tabindex: seat === player.seat ? 0 : -1,
        },
      ),
    )),
    h("div", {
      id: `${id}-panel`,
      class: "faction-subpanel",
      role: "tabpanel",
      "aria-labelledby": `${id}-${seat}`,
      tabindex: 0,
    }, content),
  );
}

function opponent(view, rival) {
  const player = view.players[rival - 1];
  return [
    panel(
      h("span", { class: factionClass(player) + " faction-detail-row" },
        factionIcon(player.seat, player.faction),
        wormName(player),
        player.profile ? profileInfo(player.profile) : null,
        " · Public information",
      ),
      h(
        "dl",
        { class: "player-summary" },
        [
          ["Score", player.scoreRemoved ? "Marker removed" : player.score + " VP"],
          ["Cards in hand", player.handCount],
          ["Licenses in reserve", player.reserve],
          ["Processes in reserve", player.processReserve],
          ["Source cards", player.repoCount],
          ["Maintainers", player.maintainers],
          ["Samples", player.samples],
        ]
          .filter(([, value]) => value != null)
          .flatMap(([label, value]) => [h("dt", {}, label), h("dd", {}, value)]),
      ),
      player.effects.length
        ? h(
            "details",
            { class: "public-effects" },
            h("summary", {}, `Public effects · ${player.effects.length}`),
            h(
              "div",
              { class: "card-grid" },
              player.effects.map((card) => cardTile(card)),
            ),
          )
        : null,
    ),
    expansionPanel(view, player),
    wormPanel(view, player, undefined, false),
    view.worms?.[player.seat - 1] ? subroutineMarket(view) : null,
    player.faction === "IBM" ? queuePanel(view) : null,
    player.faction === "Virus" ? virusGarden(view, true) : null,
    player.faction === "Microsoft"
      ? microsoftTracks(view.microsoftTracks)
      : null,
  ].filter(Boolean);
}

function outcome(view) {
  const victor = view.players[view.winner - 1];
  return panel(
    "Match complete",
    h("h3", {}, `${victor.faction} wins · ${view.victory}`),
    view.winningCard ? h("p", {}, view.winningCard) : null,
    view.coalition
      ? h(
          "p",
          {},
          `${view.players[view.coalition - 1].faction} shares the victory.`,
        )
      : null,
    h("a", { href: "/" }, "Return home"),
  );
}

export function createMatchScreen(
  root,
  submit,
  requestChoices,
  { matchMenu, matchNotice },
) {
  root.classList.add("match-app");
  const live = h("p", {
    class: "screen-reader",
    role: "status",
    "aria-live": "polite",
  });
  const main = h("div", { class: "match-shell" });
  const effects = h("div", { class: "match-effects", "aria-hidden": "true" });
  root.replaceChildren(live, main, effects);
  let view, selected, rival, sheetSeat, draft, boardObserver, notice;
  let actionsLoaded = false;
  const setupDraftKey = () =>
    "sudo:placement:" + location.pathname + ":" + view.seat;
  const setupCommand = (command) =>
    command === "draft" ||
    command === "keep" ||
    command === "place-landmark" ||
    command?.startsWith("setup-");
  let result,
    scoreChanges = [],
    animateNext = false,
    changedPhase;
  const feedback = feedbackSettings();
  const mixer = soundMixer();
  const phone = matchMedia("(max-width: 760px)");
  phone.addEventListener("change", () => {
    if (!phone.matches && tab === "Actions") tab = "Board";
    render();
  });
  let audition = "response";
  let phoneMenu = false;
  let settingsOpen = false;
  let handIndex = 0;
  for (const event of ["pointerdown", "keydown"])
    root.addEventListener(event, () => {
      if (feedback.values.audio) void mixer.enable().catch(() => {});
    });
  const preferences = () =>
    h(
      "div",
      { class: "feedback-tools" },
      button(uiIcon("settings"), () => {
        settingsOpen = !settingsOpen;
        if (settingsOpen) matchNotice.open = false;
        render();
      }, {
        id: "match-settings",
        "aria-label": "Settings",
        "aria-controls": "match-feedback",
        "aria-expanded": String(settingsOpen),
      }),
      matchNotice,
      h(
        "section",
        {
          class: "match-feedback",
          id: "match-feedback",
          hidden: !settingsOpen,
          "aria-label": "Game settings",
          onkeydown: (event) => {
            if (event.key !== "Escape") return;
            settingsOpen = false;
            render();
            focus("#match-settings");
          },
        },
        h("h2", {}, "Feedback settings"),
        button(
          feedback.values.audio ? "Sound on" : "Sound muted",
          async () => {
            if (feedback.values.audio) {
              mixer.stop();
              feedback.update({ audio: false });
            } else {
              try {
                if (!(await mixer.enable())) return;
                feedback.update({ audio: true });
                mixer.play("response", feedback.values.volume);
              } catch {
                return;
              }
            }
            render();
          },
          {
            id: "sound-toggle",
            "aria-label": feedback.values.audio
              ? "Mute game sounds"
              : "Enable game sounds",
            "aria-pressed": String(feedback.values.audio),
          },
        ),
        h(
          "div",
          { class: "choice-row" },
          field(
            "Effects volume",
            h("input", {
              type: "range",
              min: 0,
              max: 100,
              value: Math.round(feedback.values.volume * 100),
              oninput: (event) =>
                feedback.update({ volume: Number(event.target.value) / 100 }),
            }),
          ),
          field(
            "Sound sample",
            h(
              "select",
              {
                "aria-label": "Sound sample",
                onchange: (event) => {
                  audition = event.target.value;
                },
              },
              Object.entries(cues).map(([id, { label }]) =>
                h("option", { value: id, selected: audition === id }, label),
              ),
            ),
          ),
          button(
            "Play sample",
            async () => {
              if (feedback.values.audio && (await mixer.enable()))
                mixer.play(audition, feedback.values.volume);
            },
            { disabled: !feedback.values.audio },
          ),
          field(
            "Motion",
            h(
              "select",
              {
                "aria-label": "Motion",
                onchange: (event) => {
                  feedback.update({ motion: event.target.value });
                  main.classList.toggle(
                    "reduce-map-motion",
                    feedback.reduced(),
                  );
                },
              },
              [
                ["system", "System preference"],
                ["full", "Full motion"],
                ["reduced", "Reduced motion"],
              ].map(([value, text]) =>
                h(
                  "option",
                  { value, selected: feedback.values.motion === value },
                  text,
                ),
              ),
            ),
          ),
        ),
      ),
    );
  let tab = "Board",
    mode = matchMedia("(max-width: 760px)").matches ? "list" : "graph",
    actions = [];
  let loadingActions = true;
  const startingCards = new Set();
  const choosingStartingCards = (state) =>
    Boolean(state?.keepReady && !state.keepReady[state.seat - 1]);
  let sending = false,
    epoch = 0,
    promptKey = "";
  const focus = (selector) =>
    main.querySelector(selector)?.focus({ preventScroll: true });
  matchNotice.addEventListener("toggle", () => {
    if (!matchNotice.open || !settingsOpen) return;
    settingsOpen = false;
    render();
  });
  const mapOption = (option) => Boolean(option.site || option.anchor);
  const awsSplit = ({ neighbors, minimum }) =>
    `2 at ${draft.prefix[0]} · ${neighbors.map((site) =>
      `${minimum + Number(draft.prefix.slice(1).includes(site))} at ${site}`,
    ).join(" · ")}`;

  function selectTab(name) {
    tab = name;
    phoneMenu = false;
    render();
    focus(phone.matches ? "#phone-menu" : `[data-tab="${name}"]`);
  }

  function deselectNode() {
    if (!selected) return;
    selected = null;
    render();
  }

  function selectNode(id) {
    selected = id;
    if (draft?.awsExtras?.some((option) => option.value === id)) {
      if (draft.loading || sending) return;
      selected = null;
      const index = draft.prefix.indexOf(id, 1);
      const { extras } = awsSetupDistribution(view, draft.prefix[0]);
      if (index >= 1) {
        for (const list of [draft.prefix, draft.sites, draft.labels])
          list.splice(index, 1);
      } else if (draft.prefix.length <= extras) {
        const option = draft.awsExtras.find((entry) => entry.value === id);
        draft.prefix.push(id);
        draft.sites.push(id);
        draft.labels.push(option.label);
      }
      const complete = draft.prefix.length === extras + 1;
      draft.choices = {
        ...draft.choices,
        complete,
        options: complete
          ? []
          : draft.awsExtras.filter(({ value }) => !draft.prefix.includes(value)),
      };
      render();
      focus(`[data-node="${id}"]`);
      return;
    }
    const option = draft?.choices?.options.find((option) => option.site === id);
    if (option && !draft.loading) chooseOption(option.value);
    else {
      render();
      focus(`[data-node="${id}"]`);
    }
  }

  async function queryDraft() {
    const activeDraft = draft;
    if (!activeDraft) return;
    const id = ++epoch;
    const revision = view.revision;
    activeDraft.loading = true;

    render();
    try {
      const query = (prefix) =>
        requestChoices({ revision, command: activeDraft.command, prefix });
      let prefix = [...activeDraft.prefix];
      let reply = await query(prefix);
      // Recheck a previous draft after resync and retain its longest legal prefix.
      while (prefix.length && !reply.complete && !reply.options.length) {
        prefix.pop();
        reply = await query(prefix);
      }
      const awsMultiselect =
        activeDraft.command === "setup-aws" && view.draftPlacement && prefix.length;
      // Keep the homeland's legal options available when a completed split is edited.
      const awsExtras = awsMultiselect
        ? (prefix.length === 1 ? reply : await query(prefix.slice(0, 1))).options
        : null;
      if (id !== epoch || view.revision !== revision || draft !== activeDraft)
        return;
      activeDraft.prefix = prefix;
      activeDraft.labels.length = prefix.length;
      activeDraft.sites.length = prefix.length;
      activeDraft.choices = reply;
      activeDraft.awsExtras = awsExtras;
      for (const option of reply.options)
        if (option.site) activeDraft.offeredSites.add(option.site);
      if (awsExtras || reply.options.some(mapOption)) tab = "Board";
      else if (phone.matches && activeDraft.command !== "keep") tab = "Actions";
      const march = activeDraft.command === "march" && prefix.length >= 3;
      if (!march) activeDraft.firstMove = null;
      if (
        march &&
        (!activeDraft.firstMove || activeDraft.firstMove.revision !== revision)
      ) {
        const [from, site, count] = prefix;
        const change = { kind: "move", from, site, count: Number(count) };
        const inMotion = tab === "Board" && !feedback.reduced();
        const firstMove = { ...change, revision, inMotion };
        activeDraft.firstMove = firstMove;
        if (inMotion) {
          render();
          await animateResult(main, effects, { changes: [change] }, [], null, {
            preview: true,
          });
          firstMove.inMotion = false;
        }
      }
    } catch (error) {
      if (id !== epoch) return;
      activeDraft.choices = null;
      notice = error.message;
    } finally {
      if (id === epoch && draft === activeDraft) {
        activeDraft.loading = false;
        render();
        if (draft.choices?.options.some(mapOption)) {
          focus(".board-surface [data-next-option]");
        } else {
          focus(
            "[data-next-option]:not(:disabled), [data-submit-choice]:not(:disabled), #cancel-draft",
          );
        }
      }
    }
  }

  async function open(command, prefix = []) {
    draft = {
      command,
      prefix,
      labels: prefix.map(
        (value) =>
          view.hand.find((card) => String(card.id) === value)?.name ?? value,
      ),
      sites: prefix.map(() => null),
      offeredSites: new Set(),
      choices: null,
    };
    notice = "";
    await queryDraft();
  }

  function saveSetupDraft() {
    try {
      if (setupCommand(draft?.command))
        sessionStorage.setItem(
          setupDraftKey(),
          JSON.stringify({
            revision: view.revision,
            command: draft.command,
            prefix: draft.prefix,
            labels: draft.labels,
            sites: draft.sites,
          }),
        );
      else sessionStorage.removeItem(setupDraftKey());
    } catch {
      // A restricted browser can still complete placement in the current tab.
    }
  }

  function restoreSetupDraft() {
    try {
      const saved = JSON.parse(sessionStorage.getItem(setupDraftKey()));
      if (
        saved?.revision === view.revision &&
        setupCommand(saved.command) &&
        actionNames(view).includes(saved.command)
      )
        draft = { ...saved, choices: null, offeredSites: new Set() };
    } catch {
      // An old or unavailable draft can be restarted from its legal action.
    }
  }

  function chooseOption(value) {
    if (
      sending ||
      draft?.loading ||
      !draft?.choices?.options.some((option) => option.value === value)
    )
      return;
    const option = draft.choices.options.find(
      (choice) => choice.value === value,
    );
    if (option.abend) {
      void play(draft.command, [value]);
      return;
    }
    draft.labels.push(
      (draft.command === "build" && !draft.prefix.length
        ? microsoftServices[value]
        : null) ?? option.label,
    );
    draft.prefix.push(value);
    draft.sites.push(option.site ?? null);
    void queryDraft();
  }

  async function play(command, args = []) {
    if (sending) return;
    sending = true;
    const current = draft;
    const revision = view.revision;
    render();
    try {
      const accepted = await submit(
        command,
        args,
        crypto.randomUUID(),
        revision,
      );
      if (accepted && draft === current) {
        draft = null;
        ++epoch;
      }
    } finally {
      sending = false;
      if (draft && draft === current && view.revision !== revision)
        void queryDraft();
      else render();
    }
  }

  function visibleActions() {
    if (view.winner) return [];
    const expected = actionNames(view);
    if (view.response)
      return view.response.responder === view.seat ? actions : [];
    const faction = view.players[view.active - 1].faction;
    if (
      faction === "Microsoft" &&
      view.phase === "Run" &&
      expected.includes("admin")
    ) {
      const regular = [
        "use",
        "admin",
        "march",
        "battle",
        "build",
        "issue",
        "roll-out",
        "end",
      ];
      return [
        ...expected.filter((command) => !regular.includes(command)),
        ...regular,
      ];
    }
    if (
      faction === "GNU" &&
      view.phase === "Sync" &&
      view.step === "maintainers" &&
      expected.includes("end")
    ) {
      return [
        ...new Set(["move", "battle", "recruit", "organize", ...expected]),
      ];
    }
    return expected;
  }

  function decisions() {
    if (choosingStartingCards(view))
      return panel(
        "Starting hand",
        setupProgress(view),
        tab !== "Hand" ? button("Choose starting cards", () => selectTab("Hand")) : null,
      );
    const compileStep =
      view.phase === "Run" &&
      view.step === "compile" &&
      view.players[view.active - 1].faction === "IBM";
    const localCompile =
      compileStep && view.seat === view.active && !view.response;
    const abend = view.step === "operator" ? abendNotice(result) : null;
    const battle = view.battle;
    const response = view.response;
    const waiting = response && response.responder !== view.seat;
    const wormRoll =
      response?.step === "Swift Strike" && view.wormBattleRolls
        ? "Battle roll · " + view.wormBattleRolls.join(" / ")
        : null;
    const title = response
      ? battle ||
        ["Before the roll", "Battle effects", "Choose losses"].includes(
          response.step,
        )
        ? `Battle at ${response.node} · ${response.step}`
        : response.step + (response.node ? " at " + response.node : "")
      : view.commands.startsWith("Waiting")
        ? view.commands.replace(/seat (\d+)/i, (_, seat) =>
            playerName(view, Number(seat)),
          )
        : view.phase
          ? compileStep
            ? "Run · Compile"
            : `${view.phase} actions`
          : "Setup";
    const job =
      response &&
      view.ibm?.running &&
      view.ibm.lastColumn &&
      view.players[view.active - 1].faction === "IBM"
        ? h(
            "p",
            { class: "queue-context" },
            `${view.ibm.lastColumn} job ${view.ibm.lastIndex} · ${playerName(view, response.responder)} responds`,
          )
        : null;
    const description =
      response && !job && !battle
        ? h(
            "p",
            {},
            waiting
              ? `Waiting for ${playerName(view, response.responder)} to respond.`
              : "Your choice is required to continue.",
          )
        : battle && waiting && !job
          ? h("p", {}, `Waiting for ${playerName(view, response.responder)}`)
          : null;
    if (draft) {
      const advance =
        draft.command === "end" ? continueLabel(view, localCompile) : null;
      const advancement =
        advance &&
        (view.phase === "Run" && view.players[view.active - 1].faction === "Microsoft"
          ? `Continue to Sync · ${Math.max(0, view.actionLimit - view.actionsSpent)} unused actions.`
          : actionDescription("end", view, localCompile));
      const answer = draft.choices;
      const setupTerm =
        draft.command === "setup-microsoft"
          ? ["Microsoft HQ", ...Object.values(microsoftServices)][
              draft.prefix.length
            ]
          : null;
      const buildTerm =
        draft.command === "build" ? microsoftServices[draft.prefix[0]] : null;
      const buildQuote = buildTerm
        ? view.microsoftBuild?.[draft.prefix[0]]
        : null;
      const helpTerm = setupTerm ?? draftTerms[answer?.label] ?? answer?.label;
      const card = view.hand.find(
        (card) => String(card.id) === draft.prefix[0],
      );
      const awsPlacement = draft.command === "setup-aws" && view.draftPlacement &&
        draft.prefix.length ? awsSetupDistribution(view, draft.prefix[0]) : null;
      return draftPanel(
        advance ?? label(draft.command),
        abend,
        description,
        job,
        setupProgress(view),
        awsPlacement
          ? h(
              "div",
              { class: "build-quote" },
              h("p", {}, `${awsPlacement.extras - draft.prefix.length + 1} extra processes left to place.`),
              h("p", {}, awsSplit(awsPlacement)),
            )
          : null,
        advancement ? h("p", {}, advancement) : null,
        actionDescription(draft.command, view, localCompile) &&
          draft.command !== "end" &&
          !(draft.command === "build" && !draft.prefix.length)
          ? h(
              "p",
              { class: "muted" },
              actionDescription(draft.command, view, localCompile),
            )
          : null,
        draft.prefix.length
          ? h(
              "p",
              { class: "choice-trail" },
              "Selected",
              draft.labels.map((name) =>
                h("span", { "data-choice-state": "selected" }, name),
              ),
            )
          : null,
        card && ["compile", "interrupt", "use"].includes(draft.command)
          ? cardTile(card)
          : null,
        wormRoll ? h("p", {}, wormRoll) : null,
        draft.loading
          ? h("p", { role: "status" }, "Finding legal choices…")
          : null,
        notice ? h("p", { role: "status" }, notice) : null,
        answer?.options.length
          ? h(
              "div",
              { class: "decision-term" },
              h("h3", {}, setupTerm ?? answer.label),
              info(
                helpTerm,
                wormHelp[helpTerm] ??
                  expansionHelp[helpTerm] ??
                  rules[helpTerm],
              ),
            )
          : null,
        buildQuote
          ? h(
              "div",
              { class: "build-quote" },
              h(
                "div",
                { class: "decision-term" },
                h(
                  "strong",
                  {},
                  `${buildTerm} · ${licenseCount(buildQuote.licenses)} · +${buildQuote.points} VP`,
                ),
                info(buildTerm, rules[buildTerm]),
              ),
              draft.prefix.length >= 2
                ? h(
                    "small",
                    {},
                    `Licenses selected · ${draft.prefix.length - 2}/${buildQuote.licenses}.`,
                    draft.prefix.length - 2 < buildQuote.licenses
                      ? " Choose highlighted clearings in the connected network you rule."
                      : "",
                  )
                : null,
            )
          : null,
        answer?.options.some(mapOption) && !draft.loading
          ? h(
              "p",
              { class: "muted" },
              tab === "Board"
                ? "Choose a highlighted target on the board."
                : button("Return to board", () => {
                    selectTab("Board");
                    focus(".board-surface [data-next-option]");
                  }),
            )
          : null,
        draft.firstMove && draft.firstMove.revision === view.revision
          ? h(
              "p",
              { class: "march-preview" },
              `First move preview · ${draft.firstMove.from} → ${draft.firstMove.site} · ${draft.firstMove.count}`,
            )
          : null,
        draft.command === "setup-ibm" || draft.command === "operator"
          ? operatorCards(
              view,
              (draft.command === "operator" && !draft.prefix.length) ||
                (draft.command === "setup-ibm" && draft.prefix.length === 1)
                ? answer?.options
                : null,
              chooseOption,
              sending || draft.loading,
            )
          : null,
        h(
          "div",
          {
            class:
              "choice-row" +
              (draft.command === "submit" && card ? " job-choices" : ""),
          },
          (draft.command === "operator" && !draft.prefix.length) ||
            (draft.command === "setup-ibm" && draft.prefix.length === 1)
            ? []
            : (answer?.options
                .filter((option) => !mapOption(option))
                .map((option) => {
                  const service =
                    draft.command === "build" && !draft.prefix.length
                      ? microsoftServices[option.value]
                      : null;
                  const optionHelp = expansionOptionHelp(
                    draft.command,
                    draft.prefix,
                    option.value,
                  );
                  const quote = service
                    ? view.microsoftBuild?.[option.value]
                    : null;
                  const choice = button(
                    service ?? option.label,
                    () => chooseOption(option.value),
                    {
                      "data-next-option": draft.loading ? null : option.value,
                      "data-choice-state": "selectable",
                      class: option.abend
                        ? "abend-option"
                        : option.suit
                          ? suitClass(option.suit)
                          : null,
                      disabled: sending || draft.loading,
                      "aria-describedby": quote
                        ? "build-quote-" + option.value
                        : null,
                    },
                  );
                  return service
                    ? h(
                        "div",
                        { class: "build-service-choice" },
                        h(
                          "div",
                          { class: "decision-term" },
                          choice,
                          info(service, rules[service]),
                        ),
                        quote
                          ? h(
                              "small",
                              { id: "build-quote-" + option.value },
                              `${licenseCount(quote.licenses)} · +${quote.points} VP`,
                            )
                          : null,
                        h(
                          "small",
                          { class: "service-role" },
                          serviceRoles[option.value],
                        ),
                      )
                    : option.modules
                      ? h(
                          "div",
                          { class: "decision-term" },
                          choice,
                          profileInfo(option.value, option.modules),
                        )
                      : optionHelp
                        ? h(
                            "div",
                            { class: "decision-term" },
                            choice,
                            info(option.label, optionHelp),
                          )
                        : choice;
                }) ?? []),
        ),
        card && draft.command === "submit"
          ? h(
              "div",
              { class: "job-card-preview" },
              suitBadge(card.suit),
              h("strong", {}, card.name),
              h("small", {}, cardRule(card)?.type ?? "Card"),
            )
          : null,
        answer && !answer.complete && !answer.options.length && !draft.loading
          ? h("p", {}, "No legal choices in the current state.")
          : null,
        h(
          "div",
          { class: "action-footer" },
          answer?.complete
            ? button(
                advance
                  ? localCompile
                    ? "Start Run Jobs"
                    : advance
                  : draft.command === "march"
                    ? draft.prefix.length === 3
                      ? "Confirm one move"
                      : "Confirm both moves"
                    : "Confirm " +
                      (draft.command === "build"
                        ? "build"
                        : label(draft.command)),
                () => play(draft.command, draft.prefix),
                {
                  class: "primary " + factionClass(view.players[view.seat - 1]),
                  "data-submit-choice": !draft.loading,
                  "data-choice-state": "selectable",
                  disabled: sending || draft.loading,
                },
              )
            : null,
          draft.prefix.length
            ? button(
                draft.awsExtras ? "Change homeland" : "Back",
                () => {
                  if (draft.awsExtras) draft.offeredSites.clear();
                  for (const list of [draft.prefix, draft.labels, draft.sites]) {
                    if (draft.awsExtras) list.length = 0;
                    else list.pop();
                  }
                  draft.awsExtras = null;
                  void queryDraft();
                },
                { id: "back-draft", disabled: sending || draft.loading },
              )
            : null,
          button(
            "Cancel",
            () => {
              const command = draft.command;
              draft = null;
              ++epoch;
              render();
              focus(`[data-open-action="${command}"]`);
            },
            { id: "cancel-draft", disabled: sending },
          ),
        ),
      );
    }
    return panel(
      title,
      abend,
      description,
      job,
      setupProgress(view),
      localCompile
        ? h(
            "p",
            {},
            actions.includes("compile")
              ? "Compile now, or pass to start Run Jobs."
              : actions.includes("end")
                ? "No card can be compiled with your ready Mainframes and current hand. Pass to start Run Jobs."
                : "Checking compile choices…",
          )
        : null,
      battle?.responder === view.seat && !view.interrupts?.length
        ? h("p", { class: "muted" }, "No matching Interrupt in your hand.")
        : null,
      h(
        "div",
        { class: "action-list" },
        visibleActions().map((command) => {
          const legal = actions.includes(command);
          const effect = actionDescription(command, view, localCompile);
          return button(
            h(
              "span",
              { class: "action-text" },
              h(
                "strong",
                { id: "action-name-" + command },
                command === "end"
                  ? continueLabel(view, localCompile)
                  : label(command),
              ),
              (!legal && !loadingActions) || effect
                ? h(
                    "small",
                    { id: "action-effect-" + command },
                    !legal && !loadingActions
                      ? view.players[view.seat - 1].faction === "Microsoft" &&
                        view.actionsSpent >= view.actionLimit &&
                        [
                          "march",
                          "battle",
                          "build",
                          "issue",
                          "roll-out",
                        ].includes(command)
                        ? "Action limit reached."
                        : "No legal choices right now."
                      : effect,
                  )
                : null,
            ),
            () => {
              if (
                simple.has(command) &&
                (command !== "end" || view.phase !== "Run" || localCompile)
              ) {
                void play(command);
              } else void open(command);
            },
            {
              "data-open-action": command,
              "data-choice-state": legal
                ? "selectable"
                : actionsLoaded
                  ? "unavailable"
                  : null,
              disabled: sending || loadingActions || !legal,
              "aria-labelledby": "action-name-" + command,
              "aria-describedby":
                (!legal && !loadingActions) || effect
                  ? "action-effect-" + command
                  : null,
            },
          );
        }),
      ),
      notice ? h("p", { role: "status" }, notice) : null,
      diagnostics
        ? h(
            "details",
            {},
            h("summary", {}, "Compound action"),
            h(
              "form",
              {
                onsubmit: (event) => {
                  event.preventDefault();
                  const [command, ...args] = new FormData(event.currentTarget)
                    .get("action")
                    .trim()
                    .split(/\s+/);
                  if (command) void play(command, args);
                },
              },
              field(
                "Typed action",
                h("input", { name: "action", required: true }),
              ),
              h("button", {}, "Submit action"),
              h("pre", {}, view.commands),
            ),
          )
        : null,
    );
  }

  function render() {
    if (!view) return;
    saveSetupDraft();
    const activeControl = document.activeElement;
    const actionScroll = main.querySelector(".action-scroll");
    const tabScroll = main.querySelector(".tab-scroll");
    const workspace = main.querySelector(".board-workspace");
    const tabTop = phone.matches
      ? workspace?.dataset.section === tab ? workspace.scrollTop : 0
      : tabScroll?.getAttribute("aria-label") === tab ? tabScroll.scrollTop : 0;
    const handOffset = main.querySelector(".hand-peek-cards")?.scrollLeft ?? 0;
    const actionKey = draft?.command + "/" + draft?.prefix.join(" ");
    const actionTop =
      actionScroll?.dataset.actionKey === actionKey
        ? (actionScroll.querySelector(".decision-content") ?? actionScroll)
            .scrollTop
        : 0;
    const openDisclosures = new Set(
      [...main.querySelectorAll("details[open] > summary")].map(
        (summary) => summary.getAttribute("aria-label") ?? summary.textContent,
      ),
    );
    const restore = activeControl?.id
      ? "#" + CSS.escape(activeControl.id)
      : ["tab", "node", "openAction", "nextOption", "rival", "help"].flatMap(
          (key) =>
            activeControl?.dataset[key]
              ? [
                  `[data-${key.replace(/[A-Z]/g, (c) => "-" + c.toLowerCase())}="${CSS.escape(activeControl.dataset[key])}"]`,
                ]
              : [],
        )[0];
    boardObserver?.disconnect();
    const keeping = choosingStartingCards(view);
    const handCard = (card) => {
      if (keeping) {
        const id = String(card.id);
        const chosen = startingCards.has(id);
        return cardTile(card, button(
          (chosen ? "Keeping " : "Keep ") + card.name,
          () => {
            if (!startingCards.delete(id) && startingCards.size < 3)
              startingCards.add(id);
            render();
          },
          {
            id: "keep-card-" + id,
            "aria-pressed": String(chosen),
            "data-choice-state": chosen ? "selected" : null,
            disabled: sending,
          },
        ));
      }
      const canCompile = actions.includes("compile") && cardRule(card)?.cost !== "—";
      return cardTile(card, canCompile ? button(
        "Check compile choices",
        () => open("compile", [String(card.id)]),
        {
          "data-choice-state": "selectable",
          disabled: sending || loadingActions,
        },
      ) : null);
    };
    const focusHand = (index) => {
      handIndex = Math.max(0, Math.min(view.hand.length - 1, index));
      render();
      main.querySelector("#phone-hand")?.focus({ preventScroll: true });
    };
    const phoneHand = () => {
      handIndex = Math.min(handIndex, view.hand.length - 1);
      let start;
      const count = view.hand.length - 1;
      const cards = Array.from({ length: count }, (_, offset) => {
        const index = (handIndex + offset + 1) % view.hand.length;
        const card = view.hand[index];
        return button(
          h("span", { class: "hand-corner", "aria-hidden": "true" }, suitIcons[card.suit] ?? "◇"),
          () => focusHand(index),
          {
            class: "hand-neighbor " + suitClass(card.suit),
            style: `--stack-offset:${offset + 1};z-index:${count - offset}`,
            "aria-label": "View " + card.name,
            "data-kept": startingCards.has(String(card.id)) ? "true" : null,
            title: card.name,
          },
        );
      });
      return h("div", {
        class: "phone-hand",
        id: "phone-hand",
        tabindex: 0,
        style: `--stack-count:${count}`,
        "aria-label": `Card ${handIndex + 1} of ${view.hand.length}`,
        onkeydown: (event) => {
          if (!["ArrowLeft", "ArrowRight"].includes(event.key)) return;
          event.preventDefault();
          focusHand(handIndex + (event.key === "ArrowRight" ? 1 : -1));
        },
        ontouchstart: (event) => { start = event.changedTouches[0].clientX; },
        ontouchend: (event) => {
          const shift = event.changedTouches[0].clientX - start;
          if (Math.abs(shift) > 45) focusHand(handIndex + (shift < 0 ? 1 : -1));
        },
      }, cards, handCard(view.hand[handIndex]));
    };
    const hand = () =>
      panel(
        keeping ? "Keep three starting cards" : "Your hand",
        keeping
          ? h(
              "div",
              { class: "keep-controls" },
              h("p", { role: "status" }, `${startingCards.size} of 3 selected`),
              button(
                "Confirm starting hand",
                () => play("keep", [...startingCards]),
                { class: "primary", disabled: sending || startingCards.size !== 3 },
              ),
            )
          : null,
        view.hand.length
          ? phone.matches
            ? phoneHand()
            : h("div", { class: "card-grid" }, view.hand.map(handCard))
          : h("p", {}, "Your hand is empty."),
      );
    let content, drawBoard;
    let boardView = view;
    main.classList.toggle("reduce-map-motion", feedback.reduced());
    if (tab === "Board") {
      const options = draft?.choices?.options ?? [];
      const first = draft?.firstMove;
      const preview =
        first?.revision === view.revision &&
        !first.inMotion &&
        draft.prefix.length >= 3;
      boardView = preview
        ? {
            ...view,
            nodes: view.nodes.map((node) => {
              const delta =
                node.id === first.site
                  ? first.count
                  : node.id === first.from
                    ? -first.count
                    : 0;
              if (!delta) return node;
              const processes = [...node.processes];
              processes[view.seat - 1] += delta;
              return { ...node, processes };
            }),
          }
        : view;
      const board = mapPanel(boardView, selected, options, mode, {
        pick: selectNode,
        deselect: deselectNode,
        choose: chooseOption,
        choiceLabel: draft?.choices?.label,
        choicePending: Boolean(draft?.loading || sending),
        selectedSites: draft ? new Set(draft.sites) : null,
        offeredSites: draft?.offeredSites,
        toggleList: () => {
          mode = mode === "graph" ? "list" : "graph";
          render();
          focus("#board-mode");
        },
        observe: (target, draw) => {
          drawBoard = draw;
          boardObserver = new ResizeObserver(draw);
          boardObserver.observe(target);
        },
      });
      const peek = h(
        "section",
        { class: "hand-peek", "aria-label": "Your hand" },
        h("strong", {}, `Hand · ${view.hand.length}`),
        view.hand.length
          ? h(
              "div",
              { class: "hand-peek-cards" },
              view.hand.map((card, index) =>
                button(
                  [
                    suitBadge(card.suit),
                    h("strong", {}, card.name),
                    h("small", {}, cardRule(card)?.type ?? "Card"),
                  ],
                  () => {
                    handIndex = index;
                    selectTab("Hand");
                    const tile = main.querySelector(`[data-card="${card.id}"]`);
                    tile?.focus({ preventScroll: true });
                    tile?.scrollIntoView({ block: "nearest" });
                  },
                  {
                    class: "hand-peek-card",
                    "aria-label": `Open ${card.name} in Hand`,
                  },
                ),
              ),
            )
          : h("span", { class: "muted" }, "Empty"),
      );
      board.append(peek);
      const mapTools = board.querySelector(".board-tools");
      const boardHeader = h("div", { class: "board-header" });
      mapTools.replaceWith(boardHeader);
      boardHeader.append(mapTools);
      if (draft?.awsExtras) {
        const distribution = awsSetupDistribution(view, draft.prefix[0]);
        const { extras } = distribution;
        const count = draft.prefix.length - 1;
        boardHeader.prepend(h(
          "div",
          { class: "keep-controls aws-map-selection" },
          h("p", { role: "status" },
            extras
              ? `${count} of ${extras} extra-process clearings selected. Tap or click a selected clearing to remove it.`
              : "The five processes divide evenly. Review the split and confirm."),
          phone.matches ? h("p", {}, awsSplit(distribution)) : null,
          phone.matches ? button("Confirm AWS placement",
            () => play(draft.command, draft.prefix),
            { class: "primary", disabled: sending || draft.loading || !draft.choices?.complete },
          ) : null,
        ));
      }
      if (phone.matches)
        boardHeader.prepend(button(
          draft ? label(draft.command) + " · Actions" : "Actions",
          () => selectTab("Actions"),
          { class: "phone-actions-link" },
        ));
      content = board;
    } else {
      let section;
      switch (tab) {
        case "Hand":
          section = hand();
          break;
        case "Players":
          section = factionTabs(view, "players", rival, (seat) => {
            rival = seat;
            render();
            focus(`#faction-players-${seat}`);
          }, opponent(view, rival));
          break;
        case "Faction": {
          const seat = sheetSeat ?? view.seat;
          const player = view.players[seat - 1];
          const own = seat === view.seat;
          section = factionTabs(view, "sheet", seat, (next) => {
            sheetSeat = next;
            render();
            focus(`#faction-sheet-${next}`);
          }, [
            expansionTurnSheet(view, player) ?? turnSheet(view, player) ??
              panel("Turn sheet", h("p", {}, "Available once this seat has a faction.")),
            own ? expansionPanel(view, player, true) : null,
            own ? wormPanel(view, player, {
              options: draft?.choices?.options,
              pending: draft?.loading || sending,
              choose: chooseOption,
            }) : null,
            factionGuide(player.faction),
            own && player.faction === "Virus" ? virusGarden(view) : null,
            own && player.faction === "IBM" ? queuePanel(view) : null,
            own && diagnostics ? panel("Faction state", h("pre", {}, view.details)) : null,
          ]);
          break;
        }
        case "Modules":
          section = moduleMarket(view);
          break;
        case "Log":
          section = history(view);
          break;
        case "Help":
          section = panel(
            "Game reference",
            matchMenu,
            h(
              "p",
              {},
              "Choose an action to see its legal targets and payments. Use arrow keys to move between clearings, and Enter to select.",
            ),
            h(
              "dl",
              {},
              Object.entries(rules)
                .slice(0, 9)
                .flatMap(([key, value]) => [
                  h("dt", {}, key),
                  h("dd", {}, value),
                ]),
            ),
          );
          break;
      }
      content = h(
        "div",
        { class: "tab-scroll", tabindex: 0, "aria-label": tab },
        section,
      );
    }
    main.dataset.revision = view.revision;
    main.dataset.step = view.step ?? "setup";
    const sections = phone.matches ? ["Actions", ...tabs] : tabs;
    const viewer = view.players[view.seat - 1];
    main.replaceChildren(
      h(
        "header",
        { class: "match-nav" },
        h(
          "div",
          { class: "match-chrome" },
          h("a", {
            class: "match-home",
            href: activityClientId ? activityHref("/my-rooms") : "/",
            "aria-label": activityClientId ? "My rooms" : "Home",
          }, h("img", {
            src: "/assets/icons/ui/sudo.svg",
            alt: "",
            width: 32,
            height: 32,
          })),
          phone.matches
            ? button([uiIcon("menu"), tab === "Faction" ? "Turn sheet" : tab], () => {
                phoneMenu = !phoneMenu;
                render();
                if (phoneMenu) focus(`[data-tab="${tab}"]`);
              }, {
                id: "phone-menu",
                "aria-label": "Match menu · " + tab,
                "aria-expanded": String(phoneMenu),
              })
            : null,
          phone.matches ? h("span", {
            class: "match-viewer " + factionClass(viewer),
            "aria-label": viewer.faction === "Unassigned" ? "Seat " + viewer.seat : viewer.faction,
            role: "img",
          }, factionIcon(viewer.seat, viewer.faction)) : null,
          scores(view),
          preferences(),
        ),
        phone.matches && tab !== "Actions" ? turnProgress(view) : null,
        h(
          "nav",
          {
            class: "match-tabs",
            role: "tablist",
            "aria-label": "Match sections",
            hidden: phone.matches && !phoneMenu,
            onkeydown: (event) => {
              if (event.key === "Escape" && phone.matches) {
                selectTab(tab);
                return;
              }
              if (
                !["ArrowLeft", "ArrowRight", "Home", "End"].includes(event.key)
              )
                return;
              const index = sections.indexOf(event.target.dataset.tab ?? tab);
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
              if (phone.matches) focus(`[data-tab="${sections[next]}"]`);
              else selectTab(sections[next]);
            },
          },
          sections.map((name) =>
            button(
              name === "Faction" ? "Turn sheet" : name,
              () => selectTab(name),
              {
                id: `match-tab-${name}`,
                role: "tab",
                "data-tab": name,
                "aria-selected": String(tab === name),
                "aria-controls": "match-panel",
                tabindex: tab === name ? 0 : -1,
              },
            ),
          ),
        ),
      ),
      h(
        "div",
        {
          id: "match-panel",
          role: "tabpanel",
          "aria-labelledby": `match-tab-${tab}`,
        },
        h(
          "div",
          { class: "board-workspace", "data-section": tab },
          tab === "Actions" ? null : content,
          phone.matches && tab !== "Actions" ? null : h(
            "aside",
            { class: "map-dock", "aria-label": "Match actions" },
            turnProgress(view),
            h(
              "div",
              {
                class: "action-scroll",
                "data-action-key": actionKey,
                tabindex: 0,
                "aria-label": "Available actions",
              },
              view.winner ? outcome(view) : decisions(),
            ),
          ),
        ),
      ),
    );
    drawBoard?.();
    // Match renders replace controls. Keep every ring on the same timeline,
    // including an unchanged control that was just recreated or revealed.
    for (const animation of main.getAnimations({ subtree: true }))
      if (animation.animationName === "action-ripple") animation.startTime = 0;
    for (const player of view.players) {
      const faction = factionTone(player.faction);
      main.style.setProperty(
        `--seat-${player.seat}`,
        faction === "dancing-bears"
          ? "var(--faction-dancing-bears-ink)"
          : `var(--faction-${faction}, var(--seat-default))`,
      );
    }
    decorateMatchText(main, view.players);
    for (const summary of main.querySelectorAll("details > summary")) {
      if (
        openDisclosures.has(
          summary.getAttribute("aria-label") ?? summary.textContent,
        )
      )
        summary.parentElement.open = true;
    }
    const nextTab = main.querySelector(".tab-scroll");
    if (phone.matches) main.querySelector(".board-workspace").scrollTop = tabTop;
    else if (nextTab) nextTab.scrollTop = tabTop;
    const nextHand = main.querySelector(".hand-peek-cards");
    if (nextHand) nextHand.scrollLeft = handOffset;
    const nextScroll = main.querySelector(".action-scroll");
    if (nextScroll)
      (nextScroll.querySelector(".decision-content") ?? nextScroll).scrollTop =
        actionTop;
    if (matchNotice.contains(activeControl))
      activeControl.focus({ preventScroll: true });
    else if (restore) focus(restore);
    if (tab === "Board" && result) highlightResult(main, result);
    if (animateNext && !feedback.reduced()) {
      animateResult(main, effects, result, scoreChanges, changedPhase);
      decorateMatchText(effects, view.players);
    }
    animateNext = false;
  }

  async function loadActions(revision) {
    try {
      const response = await requestChoices({ revision });
      if (view.revision !== revision) return;
      actions = response.actions;
      actionsLoaded = true;
      loadingActions = false;
      render();
    } catch (error) {
      if (view.revision === revision) {
        notice = error.message;
        render();
      }
    }
  }

  return {
    update(next, liveUpdate = true) {
      if (next.revision === view?.revision) return;
      const previous = view;
      const latest = next.results?.at(-1);
      const fresh = latest && latest.frame !== result?.frame;
      if (fresh) {
        result = latest;
        animateNext = Boolean(previous && liveUpdate);
        changedPhase = previous?.phase !== next.phase ? next.phase : null;
        scoreChanges = animateNext
          ? next.players.flatMap((player, i) => {
              const delta = player.score - previous.players[i].score;
              return delta
                ? [
                    player.faction +
                      " " +
                      (delta > 0 ? "+" : "") +
                      delta +
                      " VP",
                  ]
                : [];
            })
          : [];
      }
      if (previous && liveUpdate && feedback.values.audio)
        mixer.play(
          resultCue(next, previous, fresh ? latest : null),
          feedback.values.volume,
        );
      const key = next.response
        ? `${next.response.node}/${next.response.step}/${next.response.responder}`
        : next.commands;
      if (next.response && key !== promptKey) selected = next.response.node;
      view = next;
      if (choosingStartingCards(next) && !choosingStartingCards(previous)) {
        draft = null;
        tab = "Hand";
      } else if (!choosingStartingCards(next)) {
        startingCards.clear();
      }
      if (!previous) restoreSetupDraft();
      rival ??=
        view.players.find((player) => player.seat !== view.seat)?.seat ??
        view.seat;
      const abend =
        fresh && latest.changes.find((change) => change.kind === "abend");
      if (abend) {
        live.textContent = `SYSTEM ABEND. IBM lost ${abend.pointsLost} VP. The queue was cleared. Choose a replacement operator.`;
        promptKey = key;
      } else if (key !== promptKey) {
        live.textContent = view.response
          ? `${view.response.step}${view.response.node ? " at " + view.response.node : ""}. ${playerName(view, view.response.responder)} responds.`
          : view.winner
            ? `Match complete. ${playerName(view, view.winner)} wins.`
            : view.phase
              ? `${playerName(view, view.active)} · ${view.phase}.`
              : "Match setup.";
        promptKey = key;
      } else if (fresh && previous && latest.text.trim()) {
        live.textContent =
          "Latest result. " + resultText(latest, view).trim().split("\n")[0];
      }
      if (
        view.commands.startsWith("Waiting") ||
        (view.response && view.response.responder !== view.seat)
      )
        actions = [];
      loadingActions = true;
      notice = "";
      render();
      void loadActions(view.revision);
      if (draft && !sending) void queryDraft();
    },
  };
}
