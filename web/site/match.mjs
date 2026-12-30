import { reconcileDraft, reduceNavigation, reducePrefix } from "./react/room-data.mjs";
import { mountMatchPane } from "./react/match-pane.mjs";
import { matchAssets } from "./match-assets.mjs";
import {
  profileInfo,
  wormName,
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
  actionDescription,
  actionLabel as label,
  actionOptionDescription,
  continueLabel,
  termDescription,
  spaceXOperationLabel,
} from "./descriptions.mjs";
import { soundMixer } from "./cues.mjs";
import { currentStep, info, operatorCards } from "./turn.mjs";
import { button, element as h, field, panel } from "./ui.mjs";
import {
  cardRule,
  cardTile,
  rules,
  suitClass,
  suitBadge,
} from "./rules.mjs";
import { decorateMatchText, mapPanel } from "./board.mjs";
import {
  factionClass,
  factionIcon,
  factionTone,
  suitIcons,
  uiIcon,
} from "./assets/icons.mjs";
import { cues } from "./assets/sound.mjs";

const tabs = ["Board", "Faction", "Hand", "Players", "Modules", "Log", "Help"];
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

const reactTabs = new Set(["Modules", "Players", "Faction"]);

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
  let view, rival, sheetSeat, draft, boardObserver, notice;
  let navigation = { tab: "Board", selected: null, phoneMenu: false };
  const navigate = (event) => { navigation = reduceNavigation(navigation, event); };
  let actionsLoaded = false;
  let matchPane;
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
    if (!phone.matches && navigation.tab === "Actions") navigate({ type: "tab", tab: "Board" });
    render();
  });
  let audition = "response";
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
  let mode = matchMedia("(max-width: 760px)").matches ? "list" : "graph",
    actions = [],
    spaceXOperations = [];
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
    navigate({ type: "tab", tab: name, closeMenu: true });
    render();
    focus(phone.matches ? "#phone-menu" : `[data-tab="${name}"]`);
  }

  function deselectNode() {
    if (!navigation.selected) return;
    navigate({ type: "select", site: null });
    render();
  }

  function selectNode(id) {
    navigate({ type: "select", site: id });
    if (draft?.awsExtras?.some((option) => option.value === id)) {
      if (draft.loading || sending) return;
      navigate({ type: "select", site: null });
      const index = draft.prefix.indexOf(id, 1);
      const { extras } = awsSetupDistribution(view, draft.prefix[0]);
      if (index >= 1) {
        Object.assign(draft, reducePrefix(draft, { type: "remove", index }));
      } else if (draft.prefix.length <= extras) {
        const option = draft.awsExtras.find((entry) => entry.value === id);
        Object.assign(draft, reducePrefix(draft, { type: "add", option: { ...option, site: id } }));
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
      const current = () => id === epoch && view.revision === revision && draft === activeDraft;
      const checked = await reconcileDraft(activeDraft.prefix, query, current);
      if (!checked) return;
      const { prefix, reply } = checked;
      const awsMultiselect =
        activeDraft.command === "setup-aws" && view.draftPlacement && prefix.length;
      // Keep the homeland's legal options available when a completed split is edited.
      const awsExtras = awsMultiselect
        ? (prefix.length === 1 ? reply : await query(prefix.slice(0, 1))).options
        : null;
      if (!current()) return;
      if (activeDraft.fixedOption && prefix[0] !== activeDraft.fixedOption) {
        draft = null;
        render();
        return;
      }
      Object.assign(activeDraft, reducePrefix(activeDraft, { type: "trim", size: prefix.length }));
      activeDraft.choices = reply;
      activeDraft.awsExtras = awsExtras;
      for (const option of reply.options)
        if (option.site) activeDraft.offeredSites.add(option.site);
      if (awsExtras || reply.options.some(mapOption)) navigate({ type: "tab", tab: "Board" });
      else if (phone.matches && activeDraft.command !== "keep") navigate({ type: "tab", tab: "Actions" });
      const march = activeDraft.command === "march" && prefix.length >= 3;
      if (!march) activeDraft.firstMove = null;
      if (
        march &&
        (!activeDraft.firstMove || activeDraft.firstMove.revision !== revision)
      ) {
        const [from, site, count] = prefix;
        const change = { kind: "move", from, site, count: Number(count) };
        const inMotion = navigation.tab === "Board" && !feedback.reduced();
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

  async function open(command, prefix = [], fixedOption = null) {
    draft = {
      command,
      prefix,
      fixedOption,
      labels: prefix.map(
        (value) =>
          value === fixedOption
            ? spaceXOperationLabel(value)
            : view.hand.find((card) => String(card.id) === value)?.name ?? value,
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
    const label = draft.command === "build" && !draft.prefix.length ? microsoftServices[value] : undefined;
    Object.assign(draft, reducePrefix(draft, { type: "add", option, label }));
    void queryDraft();
  }

  async function play(command, args = []) {
    if (sending) return;
    sending = true;
    const current = draft;
    const revision = view.revision;
    render();
    try {
      const accepted = await submit(command, args, revision);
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
    const { tab } = navigation;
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
      const effect =
        actionOptionDescription(draft.command, draft.prefix[0]) ??
        actionDescription(draft.command, view, localCompile);
      const advance =
        draft.command === "end" ? continueLabel(view, localCompile) : null;
      const advancement =
        advance && actionDescription("end", view, localCompile, true);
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
      const draftLabel = draft.fixedOption
        ? spaceXOperationLabel(draft.fixedOption)
        : label(draft.command);
      return draftPanel(
        advance ?? draftLabel,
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
        effect &&
          draft.command !== "end" &&
          !(draft.command === "build" && !draft.prefix.length)
          ? h(
              "p",
              { class: "muted" },
              effect,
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
                termDescription(helpTerm),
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
              navigation.tab === "Board"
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
                  const optionHelp = draft.prefix.length
                    ? null
                    : actionOptionDescription(draft.command, option.value);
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
                        : draftLabel),
                () => play(draft.command, draft.prefix),
                {
                  class: "primary " + factionClass(view.players[view.seat - 1]),
                  "data-submit-choice": !draft.loading,
                  "data-choice-state": "selectable",
                  disabled: sending || draft.loading,
                },
              )
            : null,
          draft.prefix.length > Number(Boolean(draft.fixedOption))
            ? button(
                draft.awsExtras ? "Change homeland" : "Back",
                () => {
                  if (draft.awsExtras) draft.offeredSites.clear();
                  Object.assign(draft, reducePrefix(draft, {
                    type: "trim", size: draft.awsExtras ? 0 : draft.prefix.length - 1,
                  }));
                  draft.awsExtras = null;
                  void queryDraft();
                },
                { id: "back-draft", disabled: sending || draft.loading },
              )
            : null,
          button(
            "Cancel",
            () => {
              const { command, fixedOption } = draft;
              draft = null;
              ++epoch;
              render();
              focus(fixedOption
                ? `[data-open-option="${fixedOption}"]`
                : `[data-open-action="${command}"]`);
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
        visibleActions().flatMap((command) =>
          command === "spacex"
            ? spaceXOperations.map(({ value, legal }) => ({ command, option: value, legal }))
            : [{ command, legal: actions.includes(command) }],
        ).map(({ command, option, legal }) => {
          const id = option ? command + "-" + option : command;
          const effect = option
            ? actionOptionDescription(command, option)
            : actionDescription(command, view, localCompile);
          return button(
            h(
              "span",
              { class: "action-text" },
              h(
                "strong",
                { id: "action-name-" + id },
                command === "end"
                  ? continueLabel(view, localCompile)
                  : option ? spaceXOperationLabel(option) : label(command),
              ),
              (!legal && !loadingActions) || effect
                ? h(
                    "small",
                    { id: "action-effect-" + id },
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
              } else if (option) void open(command, [option], option);
              else void open(command);
            },
            {
              "data-open-action": command,
              "data-open-option": option,
              "data-choice-state": legal
                ? "selectable"
                : actionsLoaded
                  ? "unavailable"
                  : null,
              disabled: sending || loadingActions || !legal,
              "aria-labelledby": "action-name-" + id,
              "aria-describedby":
                (!legal && !loadingActions) || effect
                  ? "action-effect-" + id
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
    const { tab, selected, phoneMenu } = navigation;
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
    const reactPane = reactTabs.has(tab);
    const keepReactPane = reactPane && workspace?.dataset.section === tab;
    if (!keepReactPane && matchPane) {
      matchPane.unmount();
      matchPane = null;
    }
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
          draft
            ? (draft.fixedOption ? spaceXOperationLabel(draft.fixedOption) : label(draft.command)) + " · Actions"
            : "Actions",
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
      if (!keepReactPane) {
        content = h(
          "div",
          { class: "tab-scroll", tabindex: 0, "aria-label": tab,
            "data-react-pane": reactPane ? "" : null },
          section,
        );
        if (reactPane) matchPane = mountMatchPane(content, matchAssets);
      }
    }
    main.dataset.revision = view.revision;
    main.dataset.step = view.step ?? "setup";
    const sections = phone.matches ? ["Actions", ...tabs] : tabs;
    const viewer = view.players[view.seat - 1];
    const header = h(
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
              navigate({ type: "menu", open: !phoneMenu });
              render();
              if (navigation.phoneMenu) focus(`[data-tab="${tab}"]`);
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
    );
    const nextPanel = h(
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
    );
    if (keepReactPane) {
      // Keep the React pane connected while the legacy match shell refreshes.
      main.firstElementChild.replaceWith(header);
      actionScroll?.closest(".map-dock")?.remove();
      const dock = nextPanel.querySelector(".map-dock");
      if (dock) workspace.append(dock);
    } else main.replaceChildren(header, nextPanel);
    if (matchPane) {
      const showFaction = (group, seat) => {
        if (group === "players") rival = seat;
        else sheetSeat = seat;
        render();
        focus(`#faction-${group}-${seat}`);
      };
      matchPane.render(view, tab === "Players" ? {
        name: tab,
        seat: rival,
        choose: (seat) => showFaction("players", seat),
      } : tab === "Faction" ? {
        name: tab,
        seat: sheetSeat ?? view.seat,
        choose: (seat) => showFaction("sheet", seat),
        diagnostics,
        choice: {
          options: draft?.choices?.options,
          pending: Boolean(draft?.loading || sending),
          choose: chooseOption,
        },
      } : { name: "Modules" });
    }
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
    else if (restore && activeControl !== document.activeElement) focus(restore);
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
      spaceXOperations = response.spaceXOperations ?? [];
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
      if (next.response && key !== promptKey) navigate({ type: "select", site: next.response.node ?? null });
      view = next;
      if (choosingStartingCards(next) && !choosingStartingCards(previous)) {
        draft = null;
        navigate({ type: "tab", tab: "Hand" });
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
      spaceXOperations = [];
      notice = "";
      render();
      void loadActions(view.revision);
      if (draft && !sending) void queryDraft();
    },
  };
}
