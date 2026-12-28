import {
  profileInfo,
  subroutineMarket,
  wormHelp,
  wormName,
  wormPanel,
} from "./worms.mjs";
import { actionNames } from "./action-names.mjs";
import { activityClientId } from "./api.mjs";
import { activityHref } from "./activity.mjs";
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
  moduleIcons,
  serviceIcon,
  suitIcons,
} from "./assets/icons.mjs";
import { cues } from "./assets/sound.mjs";

const tabs = ["Board", "Faction", "Hand", "Players", "Modules", "Log", "Help"];
const names = {
  end: "Finish phase",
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
    return {
      Init: "Start Run.",
      Run: "End Run and enter Sync.",
      Sync: "Complete this Sync step.",
    }[view.phase];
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
    { class: "match-scores", "aria-label": "Scores" },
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
  return panel(
    "Modules",
    h(
      "table",
      { class: "module-market" },
      h(
        "thead",
        {},
        h(
          "tr",
          {},
          ["Module", "To compile", "Compiled owners", "Worm inventory"].map(
            (name) => h("th", { scope: "col" }, name),
          ),
        ),
      ),
      h(
        "tbody",
        {},
        view.moduleMarket.map((module) =>
          h(
            "tr",
            {},
            h(
              "th",
              { scope: "row" },
              h(
                "span",
                { class: "module-icon", "aria-hidden": "true" },
                moduleIcons[module.name],
              ),
              module.name,
            ),
            h("td", {}, module.available),
            h(
              "td",
              {},
              module.owners.some(Boolean)
                ? module.owners.flatMap((count, index) =>
                    count
                      ? [
                          h(
                            "span",
                            { class: factionClass(view.players[index]) },
                            `${view.players[index].faction} ×${count}`,
                          ),
                        ]
                      : [],
                  )
                : "—",
            ),
            h(
              "td",
              {},
              Array.isArray(module.wormInventories)
                ? module.wormInventories.some(Boolean)
                  ? module.wormInventories.flatMap((count, i) =>
                      count
                        ? [
                            h(
                              "span",
                              { class: factionClass(view.players[i]) },
                              wormName(view.players[i]) + " ×" + count,
                            ),
                          ]
                        : [],
                    )
                  : "—"
                : module.wormInventory || "—",
            ),
          ),
        ),
      ),
    ),
  );
}

function opponent(view, rival, choose) {
  const player = view.players[rival - 1];
  return [
    panel(
      "Players",
      h(
        "div",
        { class: "choice-row" },
        view.players.map((p) =>
          button(
            [factionIcon(p.seat, p.faction), " " + p.faction],
            () => choose(p.seat),
            {
              class: factionClass(p),
              "data-rival": p.seat,
              "aria-pressed": String(p.seat === rival),
            },
          ),
        ),
      ),
    ),
    panel(
      `${player.faction} · Public information`,
      h(
        "ul",
        { class: "public-counts" },
        [
          player.scoreRemoved ? "Score marker removed" : player.score + " VP",
          player.handCount + " cards in hand",
          player.reserve != null
            ? player.reserve + " licenses in reserve"
            : null,
          player.processReserve != null
            ? player.processReserve + " processes in reserve"
            : null,
          player.repoCount != null ? player.repoCount + " source cards" : null,
          player.maintainers != null
            ? player.maintainers + " Maintainers"
            : null,
          player.samples != null ? player.samples + " Samples" : null,
          player.pawn ? titleCase(player.profile) + " profile" : null,
        ]
          .filter(Boolean)
          .map((line) => h("li", {}, line)),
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
    wormPanel(view, player),
    player.faction === "IBM" ? queuePanel(view) : null,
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
  let view, selected, rival, draft, boardObserver, notice;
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
  let audition = "response";
  for (const event of ["pointerdown", "keydown"])
    root.addEventListener(event, () => {
      if (feedback.values.audio) void mixer.enable().catch(() => {});
    });
  const preferences = () =>
    h(
      "div",
      { class: "feedback-tools" },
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
        "details",
        { class: "feedback-settings" },
        h("summary", {}, "Feedback settings"),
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
      matchNotice,
    );
  let tab = "Board",
    mode = matchMedia("(max-width: 760px)").matches ? "list" : "graph",
    actions = [];
  let loadingActions = true;
  let sending = false,
    epoch = 0,
    promptKey = "";
  const focus = (selector) =>
    main.querySelector(selector)?.focus({ preventScroll: true });
  const mapOption = (option) => Boolean(option.site || option.anchor);

  function selectTab(name) {
    tab = name;
    render();
    focus(`[data-tab="${name}"]`);
  }

  function deselectNode() {
    if (!selected) return;
    selected = null;
    render();
  }

  function selectNode(id) {
    selected = id;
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
      if (id !== epoch || view.revision !== revision || draft !== activeDraft)
        return;
      activeDraft.prefix = prefix;
      activeDraft.labels.length = prefix.length;
      activeDraft.sites.length = prefix.length;
      activeDraft.choices = reply;
      for (const option of reply.options)
        if (option.site) activeDraft.offeredSites.add(option.site);
      if (reply.options.some(mapOption)) tab = "Board";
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
      return draftPanel(
        localCompile && draft.command === "end"
          ? "Pass compile"
          : label(draft.command),
        abend,
        description,
        job,
        setupProgress(view),
        draft.command === "end" && view.phase === "Run"
          ? h(
              "p",
              {},
              view.ibm?.running &&
                view.players[view.active - 1].faction === "IBM"
                ? "Finish the queue and continue to Sync."
                : localCompile
                  ? "Pass optional compilation and start Run Jobs."
                  : `Continue to Sync · ${Math.max(0, view.actionLimit - view.actionsSpent)} unused actions.`,
            )
          : null,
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
                localCompile && draft.command === "end"
                  ? "Start Run Jobs"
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
                "Back",
                () => {
                  draft.prefix.pop();
                  draft.labels.pop();
                  draft.sites.pop();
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
          return button(
            h(
              "span",
              { class: "action-text" },
              h(
                "strong",
                { id: "action-name-" + command },
                localCompile && command === "end"
                  ? "Pass compile"
                  : label(command),
              ),
              (!legal && !loadingActions) ||
                actionDescription(command, view, localCompile)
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
                      : actionDescription(command, view, localCompile),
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
                (!legal && !loadingActions) ||
                actionDescription(command, view, localCompile)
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
    const tabTop =
      tabScroll?.getAttribute("aria-label") === tab ? tabScroll.scrollTop : 0;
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
    const hand = () =>
      panel(
        "Your hand",
        view.hand.length
          ? h(
              "div",
              { class: "card-grid" },
              view.hand.map((card) =>
                cardTile(
                  card,
                  actions.includes("compile") && cardRule(card)?.cost !== "—"
                    ? button(
                        "Check compile choices",
                        () => open("compile", [String(card.id)]),
                        {
                          "data-choice-state": "selectable",
                          disabled: sending || loadingActions,
                        },
                      )
                    : null,
                ),
              ),
            )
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
              view.hand.map((card) =>
                button(
                  [
                    suitBadge(card.suit),
                    h("strong", {}, card.name),
                    h("small", {}, cardRule(card)?.type ?? "Card"),
                  ],
                  () => {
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
      content = board;
    } else {
      let section;
      switch (tab) {
        case "Hand":
          section = hand();
          break;
        case "Players":
          section = opponent(view, rival, (seat) => {
            rival = seat;
            render();
            focus(`[data-rival="${seat}"]`);
          });
          break;
        case "Faction":
          section = [
            expansionTurnSheet(view) ?? turnSheet(view),
            wormPanel(view, view.players[view.seat - 1]),
            factionGuide(view.players[view.seat - 1].faction),
            view.players[view.seat - 1].faction === "IBM"
              ? queuePanel(view)
              : null,
            diagnostics
              ? panel("Faction state", h("pre", {}, view.details))
              : null,
          ];
          break;
        case "Modules":
          section = [moduleMarket(view), subroutineMarket(view)];
          break;
        case "Log":
          section = history(view);
          break;
        case "Help":
          section = panel(
            "Game reference",
            activityClientId
              ? h("a", { href: activityHref("/my-rooms") }, "My rooms")
              : h("a", { href: "/" }, "Room home"),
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
    main.replaceChildren(
      h(
        "header",
        { class: "match-nav" },
        scores(view),
        preferences(),
        h(
          "nav",
          {
            class: "match-tabs",
            role: "tablist",
            "aria-label": "Match sections",
            onkeydown: (event) => {
              if (
                !["ArrowLeft", "ArrowRight", "Home", "End"].includes(event.key)
              )
                return;
              const index = tabs.indexOf(tab);
              const next =
                event.key === "Home"
                  ? 0
                  : event.key === "End"
                    ? tabs.length - 1
                    : (index +
                        (event.key === "ArrowRight" ? 1 : -1) +
                        tabs.length) %
                      tabs.length;
              event.preventDefault();
              selectTab(tabs[next]);
            },
          },
          tabs.map((name) =>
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
          { class: "board-workspace" },
          content,
          h(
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
    if (nextTab) nextTab.scrollTop = tabTop;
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
