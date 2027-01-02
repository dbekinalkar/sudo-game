import { landscapes } from "./positions.mjs";
import { isProbePayment, reconcileDraft, reduceNavigation, reducePrefix, savedSetupDraftSchema } from "./react/room-data.mjs";
import { mountActionRail, mountMatchHeader, mountMatchPane } from "./react/match-pane.mjs";
import { matchAssets } from "./match-assets.mjs";
import {
  wormName,
} from "./worms.mjs";
import { actionNames } from "./action-names.mjs";
import { activityHref, activityScoreboardSharing } from "./activity.mjs";
import { awsSetupDistribution } from "./setup.mjs";
import {
  feedbackSettings,
  highlightResult,
  animateResult,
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
import { element as h } from "./ui.mjs";
import { rules } from "./rules.mjs";
import { decorateMatchText, drawBoard, regionPosition } from "./board.mjs";
import { factionTone } from "./assets/icons.mjs";
import { cues } from "./assets/sound.mjs";

import type { MatchSection, DraftPrefix } from "../client/match-state.js";
import type { MatchProjection, ActionMenu, ChoiceOption, ChoiceQuery, LegalChoices } from "../client/protocol.js";
import type { ActionControls } from "../client/action-rail.js";
import type { FeedbackControls } from "../client/match-header.js";
import type { BoardControls } from "../client/board.js";
import type { MatchResult } from "./results.mjs";
import type { createAccountControls } from "./account.mjs";

interface Draft extends DraftPrefix {
  command: string;
  offeredSites: Set<string>;
  fixedOption?: string;
  choices?: LegalChoices;
  loading?: boolean;
  awsExtras?: ChoiceOption[];
  firstMove?: { revision: number; from: string; site: string; count: number; inMotion: boolean };
}

interface MatchChoices {
  query: (selection: ChoiceQuery & { command: string }) => Promise<LegalChoices>;
  menu: (revision: number) => Promise<ActionMenu>;
}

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
const diagnostics = new URLSearchParams(location.search).get("debug") === "1";

const microsoftServices: Record<string, string> = {
  license: "License Generator",
  server: "Build Server",
  update: "Deployment Server",
};
function nameLogActors(text: string, view: MatchProjection, started = false) {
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

function resultText(result: MatchResult, view: MatchProjection) {
  return nameLogActors(result.text, view, result.frame > (view.firstTurnFrame ?? Infinity));
}

function playerName(view: MatchProjection, seat: number) {
  const player = view.players[seat - 1];
  return player?.faction && player.faction !== "Unassigned"
    ? wormName(player)
    : "Seat " + seat;
}

export function createMatchScreen(
  root: HTMLElement,
  submit: (command: string, args: string[], revision: number) => Promise<boolean>,
  requestChoices: MatchChoices,
  { matchMenu, matchNotice }: Pick<ReturnType<typeof createAccountControls>, "matchMenu" | "matchNotice">,
  surface = root,
  seatNames?: readonly (string | undefined)[],
) {
  const embedded = Boolean(root.closest("[data-discord-activity]"));
  const scoreboardSharing = embedded ? activityScoreboardSharing() : undefined;
  surface.classList.add("match-app");
  const live = h("p", {
    class: "screen-reader",
    role: "status",
    "aria-live": "polite",
  });
  const main = h("div", { class: "match-shell" });
  const effects = h("div", { class: "match-effects", "aria-hidden": "true" });
  const header = h("header", { class: "match-nav", "data-react-pane": "" });
  const workspace = h("div", { class: "board-workspace" });
  const matchPanel = h("div", { id: "match-panel", role: "tabpanel" }, workspace);
  main.append(header, matchPanel);
  root.replaceChildren(live, main, effects);
  const matchHeader = mountMatchHeader(header, matchAssets);
  let view: MatchProjection;
  let rival: number | undefined;
  let sheetSeat: number | undefined;
  let draft: Draft | undefined;
  let notice: string | undefined;
  let showActivityHand = false;
  let navigation: Parameters<typeof reduceNavigation>[0] = { tab: "Board", selected: null, phoneMenu: false };
  const navigate = (event: Parameters<typeof reduceNavigation>[1]) => { navigation = reduceNavigation(navigation, event); };
  let actionsLoaded = false;
  let matchPane: ReturnType<typeof mountMatchPane> | undefined;
  let paneElement: HTMLElement | undefined;
  let actionRail: ReturnType<typeof mountActionRail> | undefined;
  let dock: HTMLElement | undefined;
  const setupDraftKey = () =>
    "sudo:placement:" + location.pathname + ":" + view.seat;
  const setupCommand = (command?: string) =>
    command === "draft" ||
    command === "keep" ||
    command === "place-landmark" ||
    command?.startsWith("setup-");
  let result: MatchResult | undefined,
    scoreChanges: string[] = [],
    animateNext = false,
    changedPhase: string | null | undefined;
  const feedback = feedbackSettings();
  const mixer = soundMixer();
  const phone = matchMedia("(max-width: 760px)");
  let disposed = false;
  let replaying = false;
  let skipReplay = false;
  const replayControls = h("div", { class: "catch-up-controls", hidden: true },
    "Catching up",
    h("button", { type: "button", onclick: () => { skipReplay = true; } }, "Skip replay"),
  );
  root.append(replayControls);
  const resize = () => {
    if (!phone.matches && navigation.tab === "Actions") navigate({ type: "tab", tab: "Board" });
    render();
  };
  phone.addEventListener("change", resize);
  let handIndex = 0;
  const soundGesture = () => {
    if (feedback.values.audio) void mixer.enable().catch(() => {});
  };
  for (const event of ["pointerdown", "keydown"]) root.addEventListener(event, soundGesture);
  const feedbackControls: FeedbackControls = {
    notification: matchNotice,
    ...feedback.values,
    samples: Object.entries(cues),
    async toggleAudio() {
      if (feedback.values.audio) {
        mixer.stop();
        feedback.update({ audio: false });
      } else {
        try {
          if (await mixer.enable()) {
            feedback.update({ audio: true });
            mixer.play("response", feedback.values.volume);
          }
        } catch {
          // The player can try again after another activation.
        }
      }
      return feedback.values.audio;
    },
    setVolume(volume) {
      feedback.update({ volume });
    },
    setMotion(motion) {
      feedback.update({ motion: motion === "full" || motion === "reduced" ? motion : "system" });
      main.classList.toggle("reduce-map-motion", feedback.reduced());
    },
    async sample(id) {
      if (Object.hasOwn(cues, id) && feedback.values.audio && (await mixer.enable()))
        mixer.play(id as keyof typeof cues, feedback.values.volume);
    },
  };
  let mode = matchMedia("(max-width: 760px)").matches ? "list" : "graph",
    actions: string[] = [],
    spaceXOperations: NonNullable<ActionMenu["spaceXOperations"]> = [];
  let loadingActions = true;
  const startingCards = new Set<string>();
  const choosingStartingCards = (state?: MatchProjection) =>
    Boolean(state?.keepReady && !state.keepReady[state.seat - 1]);
  let sending = false,
    epoch = 0,
    promptKey = "";
  const focus = (selector: string) =>
    main.querySelector<HTMLElement>(selector)?.focus({ preventScroll: true });
  const mapOption = (option: ChoiceOption) => Boolean(option.site || option.anchor);
  const awsSplit = ({ neighbors, minimum }: ReturnType<typeof awsSetupDistribution>, prefix: string[]) =>
    `2 at ${prefix[0]} · ${neighbors.map((site) =>
      `${minimum + Number(prefix.slice(1).includes(site))} at ${site}`,
    ).join(" · ")}`;

  function selectTab(name: MatchSection) {
    navigate({ type: "tab", tab: name, closeMenu: true });
    render();
    focus(phone.matches ? "#phone-menu" : `[data-tab="${name}"]`);
  }

  function deselectNode() {
    if (!navigation.selected) return;
    navigate({ type: "select", site: null });
    render();
  }

  function selectNode(id: string) {
    navigate({ type: "select", site: id });
    const extra = draft?.awsExtras?.find((option) => option.value === id);
    if (draft?.awsExtras && extra) {
      if (draft.loading || sending) return;
      navigate({ type: "select", site: null });
      const index = draft.prefix.indexOf(id, 1);
      const { extras } = awsSetupDistribution(view, draft.prefix[0]);
      if (index >= 1) {
        Object.assign(draft, reducePrefix(draft, { type: "remove", index }));
      } else if (draft.prefix.length <= extras) {
        Object.assign(draft, reducePrefix(draft, { type: "add", option: { ...extra, site: id } }));
      }
      const { prefix, choices } = draft;
      if (!choices) return;
      const complete = prefix.length === extras + 1;
      draft.choices = {
        ...choices,
        complete,
        options: complete
          ? []
          : draft.awsExtras.filter(({ value }) => !prefix.includes(value)),
      };
      render();
      focus(`[data-node="${id}"]`);
      return;
    }
    const option = draft?.choices?.options.find((option) => option.site === id);
    if (option && !draft?.loading) chooseOption(option.value);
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
      const query = (prefix: string[]) =>
        requestChoices.query({ revision, command: activeDraft.command, prefix });
      const current = () => id === epoch && view.revision === revision && draft === activeDraft;
      const checked = await reconcileDraft(activeDraft.prefix, query, current);
      if (!checked) return;
      const { prefix, reply } = checked;
      const awsMultiselect =
        activeDraft.command === "setup-aws" && view.draftPlacement && prefix.length;
      // Keep the homeland's legal options available when a completed split is edited.
      const awsExtras = awsMultiselect
        ? (prefix.length === 1 ? reply : await query(prefix.slice(0, 1))).options
        : undefined;
      if (!current()) return;
      if (activeDraft.fixedOption && prefix[0] !== activeDraft.fixedOption) {
        draft = undefined;
        render();
        return;
      }
      Object.assign(activeDraft, reducePrefix(activeDraft, { type: "trim", size: prefix.length }));
      activeDraft.choices = reply;
      activeDraft.awsExtras = awsExtras;
      for (const option of reply.options)
        if (option.site) activeDraft.offeredSites.add(option.site);
      if (awsExtras || reply.options.some(mapOption)) navigate({ type: "tab", tab: "Board" });
      else if (isProbePayment(activeDraft)) {
        if (navigation.tab !== "Hand") {
          handIndex = Math.max(0, view.hand.findIndex((card) =>
            reply.options.some((option) => option.card === card.id),
          ));
        }
        navigate({ type: "tab", tab: "Hand", closeMenu: true });
      }
      else if (phone.matches && activeDraft.command !== "keep") navigate({ type: "tab", tab: "Actions" });
      else if (activeDraft.command === "probe" && navigation.tab === "Hand")
        navigate({ type: "tab", tab: "Board" });
      const march = activeDraft.command === "march" && prefix.length >= 3;
      if (!march) activeDraft.firstMove = undefined;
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
      activeDraft.choices = undefined;
      notice = error instanceof Error ? error.message : String(error);
    } finally {
      if (id === epoch && draft === activeDraft) {
        activeDraft.loading = false;
        render();
        if (draft.choices?.options.some(mapOption)) {
          focus(".board-surface [data-next-option]");
        } else if (isProbePayment(draft)) {
          focus(".tab-scroll [data-next-option]:not(:disabled)");
        } else {
          focus(
            "[data-next-option]:not(:disabled), [data-submit-choice]:not(:disabled), #cancel-draft",
          );
        }
      }
    }
  }

  async function open(command: string, prefix: string[] = [], fixedOption?: string) {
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
    };
    notice = "";
    await queryDraft();
  }

  function saveSetupDraft() {
    try {
      if (draft && setupCommand(draft.command))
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
      const stored: unknown = JSON.parse(sessionStorage.getItem(setupDraftKey()) ?? "null");
      const parsed = savedSetupDraftSchema.safeParse(stored);
      if (!parsed.success) return;
      const saved = parsed.data;
      if (
        saved.revision === view.revision &&
        setupCommand(saved.command) &&
        actionNames(view).includes(saved.command)
      )
        draft = { command: saved.command, prefix: saved.prefix, labels: saved.labels, sites: saved.sites, offeredSites: new Set() };
    } catch {
      // An old or unavailable draft can be restarted from its legal action.
    }
  }

  function chooseOption(value: string) {
    if (sending || !draft || draft.loading) return;
    const option = draft.choices?.options.find((choice) => choice.value === value);
    if (!option) return;
    if (option.abend) {
      void play(draft.command, [value]);
      return;
    }
    const label = draft.command === "build" && !draft.prefix.length ? microsoftServices[value] : undefined;
    Object.assign(draft, reducePrefix(draft, { type: "add", option, label }));
    void queryDraft();
  }

  async function play(command: string, args: string[] = []) {
    if (sending) return;
    sending = true;
    const current = draft;
    const revision = view.revision;
    render();
    try {
      const accepted = await submit(command, args, revision);
      if (accepted && draft === current) {
        draft = undefined;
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

  function render() {
    if (!view || disposed) return;
    const { tab, selected, phoneMenu } = navigation;
    if (!replaying) saveSetupDraft();
    const activeControl = document.activeElement instanceof HTMLElement ? document.activeElement : null;
    const actionScroll = main.querySelector<HTMLElement>(".action-scroll");
    const tabScroll = main.querySelector(".tab-scroll");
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
    const keeping = choosingStartingCards(view);
    const focusHand = (index: number) => {
      handIndex = Math.max(0, Math.min(view.hand.length - 1, index));
      render();
      focus("#phone-hand");
    };
    if (workspace.dataset.section !== tab) {
      matchPane?.unmount();
      paneElement?.remove();
      matchPane = undefined;
      paneElement = undefined;
      workspace.dataset.section = tab;
      matchPanel.setAttribute("aria-labelledby", `match-tab-${tab}`);
    }
    main.classList.toggle("reduce-map-motion", feedback.reduced());
    if (tab !== "Actions" && !matchPane) {
      paneElement = tab === "Board" ? h("section", {
        class: "board-surface",
        "aria-label": "Board · " + view.map,
        "data-react-pane": "",
      }) : h("div", {
        class: "tab-scroll",
        tabindex: 0,
        "aria-label": tab,
        "data-react-pane": "",
      });
      workspace.prepend(paneElement);
      matchPane = mountMatchPane(paneElement, matchAssets);
    }
    main.dataset.revision = String(view.revision);
    main.dataset.step = view.step ?? "setup";
    matchHeader.render({
      view,
      phone: phone.matches,
      phoneMenu,
      tab,
      embedded,
      seatNames,
      scoreboardSharing,
      homeUrl: embedded ? activityHref("/my-rooms") : "/",
      feedback: feedbackControls,
      selectTab,
      toggleMenu() {
        navigate({ type: "menu", open: !navigation.phoneMenu });
        render();
        if (navigation.phoneMenu) focus(`[data-tab="${tab}"]`);
      },
    });
    if (!phone.matches || tab === "Actions") {
      if (!actionRail) {
        dock = h("aside", { class: "map-dock", "aria-label": "Match actions", "data-react-pane": "" });
        workspace.append(dock);
        actionRail = mountActionRail(dock, matchAssets);
      }
      const abend = view.step === "operator" && result?.changes.find((change) => change.kind === "abend");
      const placement = draft?.command === "setup-aws" && view.draftPlacement && draft.prefix.length
        ? { ...awsSetupDistribution(view, draft.prefix[0]), prefix: draft.prefix } : null;
      actionRail.render({
        view,
        draft,
        notice,
        abendPoints: abend ? abend.pointsLost : undefined,
        board: tab === "Board",
        tab,
        actionKey,
        sending,
        loadingActions,
        actionsLoaded,
        canCompile: actions.includes("compile"),
        canPass: actions.includes("end"),
        actions: visibleActions().flatMap<ActionControls["actions"][number]>((command) =>
          command === "spacex"
            ? spaceXOperations.map(({ value, legal }) => ({ command, option: value, legal }))
            : [{ command, legal: actions.includes(command) }]),
        keeping,
        diagnostics,
        aws: placement && draft ? { left: placement.extras - placement.prefix.length + 1, split: awsSplit(placement, placement.prefix) } : undefined,
        label,
        operationName: spaceXOperationLabel,
        description: (command, localCompile, advance) => actionDescription(command, view, localCompile, advance) ?? undefined,
        optionInfo: actionOptionDescription,
        advance: (localCompile) => continueLabel(view, localCompile),
        termInfo: termDescription,
        selectHand: () => selectTab("Hand"),
        selectBoard() {
          selectTab("Board");
          focus(".board-surface [data-next-option]");
        },
        choose: chooseOption,
        confirm: () => { if (draft) void play(draft.command, draft.prefix); },
        cancel() {
          if (!draft) return;
          const { command, fixedOption } = draft;
          draft = undefined;
          ++epoch;
          if (command === "probe" && navigation.tab === "Hand")
            navigate({ type: "tab", tab: phone.matches ? "Actions" : "Board" });
          render();
          focus(fixedOption
            ? `[data-open-option="${fixedOption}"]`
            : `[data-open-action="${command}"]`);
        },
        back() {
          if (!draft) return;
          if (draft.awsExtras) draft.offeredSites.clear();
          Object.assign(draft, reducePrefix(draft, {
            type: "trim", size: draft.awsExtras ? 0 : draft.prefix.length - 1,
          }));
          draft.awsExtras = undefined;
          void queryDraft();
        },
        activate({ command, option }, localCompile) {
          if (simple.has(command) && (command !== "end" || view.phase !== "Run" || localCompile))
            void play(command);
          else if (option) void open(command, [option], option);
          else void open(command);
        },
        play,
      });
    } else if (actionRail) {
      actionRail.unmount();
      dock?.remove();
      actionRail = undefined;
      dock = undefined;
    }
    if (matchPane) {
      const showFaction = (group: "players" | "sheet", seat: number) => {
        if (group === "players") rival = seat;
        else sheetSeat = seat;
        render();
        focus(`#faction-${group}-${seat}`);
      };
      const boardControls = (): BoardControls => {
        const move = draft?.firstMove;
        const preview = move?.revision === view.revision && !move.inMotion && (draft?.prefix.length ?? 0) >= 3;
        const mapView = preview ? {
          ...view,
          nodes: view.nodes.map((node) => {
            const delta = node.id === move.site ? move.count : node.id === move.from ? -move.count : 0;
            if (!delta) return node;
            const processes = [...node.processes];
            processes[view.seat - 1] += delta;
            return { ...node, processes };
          }),
        } : view;
        const placement = draft?.awsExtras ? awsSetupDistribution(view, draft.prefix[0]) : null;
        return {
          view: mapView,
          landscapes,
          draw: drawBoard,
          regionPosition,
          selected,
          options: draft?.choices?.options ?? [],
          list: mode === "list",
          pick: selectNode,
          deselect: deselectNode,
          choose: chooseOption,
          choiceLabel: draft?.choices?.label,
          pending: Boolean(draft?.loading || sending),
          selectedSites: draft ? new Set(draft.sites.filter((site) => site !== null)) : null,
          offeredSites: draft?.offeredSites,
          activity: embedded ? {
            showHand: showActivityHand,
            toggleHand() {
              showActivityHand = !showActivityHand;
              render();
            },
          } : undefined,
          toggleList() {
            mode = mode === "graph" ? "list" : "graph";
            render();
            focus("#board-mode");
          },
          openCard(index, id) {
            handIndex = index;
            selectTab("Hand");
            const tile = main.querySelector<HTMLElement>(`[data-card="${id}"]`);
            tile?.focus({ preventScroll: true });
            tile?.scrollIntoView({ block: "nearest" });
          },
          phone: phone.matches,
          actionLabel: draft ? (draft.fixedOption ? spaceXOperationLabel(draft.fixedOption) : label(draft.command)) + " · Actions" : "Actions",
          openActions: () => selectTab("Actions"),
          aws: placement && draft ? {
            extras: placement.extras,
            count: draft.prefix.length - 1,
            split: awsSplit(placement, draft.prefix),
            disabled: sending || draft.loading || !draft.choices?.complete,
            confirm: () => { if (draft) void play(draft.command, draft.prefix); },
          } : undefined,
        };
      };
      matchPane.render(view, tab === "Board" ? {
        name: tab,
        controls: boardControls(),
      } : tab === "Players" ? {
        name: tab,
        seat: rival ?? view.seat,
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
      } : tab === "Hand" ? {
        name: tab,
        controls: {
          cards: view.hand,
          phone: phone.matches,
          index: handIndex,
          keeping,
          kept: startingCards,
          canCompile: draft?.command !== "probe" && actions.includes("compile"),
          loadingActions,
          sending,
          payment: isProbePayment(draft) ? {
            options: draft?.choices?.options ?? [],
            pending: Boolean(draft?.loading || sending),
            choose: chooseOption,
          } : undefined,
          focusCard: focusHand,
          toggleKeep(id) {
            if (!startingCards.delete(id) && startingCards.size < 3) startingCards.add(id);
            render();
          },
          confirmKeep: () => play("keep", [...startingCards]),
          compile: (id) => open("compile", [id]),
        },
      } : tab === "Log" ? {
        name: tab,
        transcript: nameLogActors(view.log, view),
      } : tab === "Help" ? {
        name: tab,
        rules,
        account: matchMenu,
      } : { name: "Modules" });
    }
    // Match renders replace controls. Keep every ring on the same timeline,
    // including an unchanged control that was just recreated or revealed.
    for (const animation of main.getAnimations({ subtree: true }))
      if (animation instanceof CSSAnimation && animation.animationName === "action-ripple") animation.startTime = 0;
    for (const player of view.players) {
      const faction = factionTone(player.faction);
      main.style.setProperty(
        `--seat-${player.seat}`,
        faction === "dancing-bears"
          ? "var(--faction-dancing-bears-ink)"
          : `var(--faction-${faction}, var(--seat-default))`,
      );
    }
    for (const summary of main.querySelectorAll("details > summary")) {
      if (
        openDisclosures.has(
          summary.getAttribute("aria-label") ?? summary.textContent,
        )
      )
        if (summary.parentElement instanceof HTMLDetailsElement) summary.parentElement.open = true;
    }
    const nextTab = main.querySelector(".tab-scroll");
    if (phone.matches) workspace.scrollTop = tabTop;
    else if (nextTab) nextTab.scrollTop = tabTop;
    const nextHand = main.querySelector(".hand-peek-cards");
    if (nextHand) nextHand.scrollLeft = handOffset;
    const nextScroll = main.querySelector<HTMLElement>(".action-scroll");
    if (nextScroll)
      (nextScroll.querySelector(".decision-content") ?? nextScroll).scrollTop =
        actionTop;
    if (activeControl && matchNotice.contains(activeControl))
      activeControl.focus({ preventScroll: true });
    else if (restore && activeControl !== document.activeElement) focus(restore);
    if (tab === "Board" && result) highlightResult(main, result);
    if (animateNext && !feedback.reduced()) {
      animateResult(main, effects, result, scoreChanges, changedPhase);
      decorateMatchText(effects, view.players);
    }
    animateNext = false;
  }

  async function loadActions(revision: number) {
    try {
      const response = await requestChoices.menu(revision);
      if (view.revision !== revision) return;
      actions = response.actions;
      spaceXOperations = response.spaceXOperations ?? [];
      actionsLoaded = true;
      loadingActions = false;
      render();
    } catch (error) {
      if (view.revision === revision) {
        notice = error instanceof Error ? error.message : String(error);
        render();
      }
    }
  }

  const screen = {
    dispose() {
      if (disposed) return;
      disposed = true;
      ++epoch;
      phone.removeEventListener("change", resize);
      for (const event of ["pointerdown", "keydown"]) root.removeEventListener(event, soundGesture);
      mixer.stop();
        matchPane?.unmount();
      actionRail?.unmount();
      matchHeader.unmount();
    },
    update(next: MatchProjection, liveUpdate = true) {
      if (next.revision === view?.revision) return;
      const previous = view;
      const latest = next.results?.at(-1);
      const fresh = latest && latest.frame !== result?.frame;
      if (fresh) {
        result = latest;
        animateNext = Boolean(previous && liveUpdate);
        changedPhase = previous?.phase !== next.phase ? next.phase : null;
        scoreChanges = previous && animateNext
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
        draft = undefined;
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
    async catchUp(history: MatchProjection[], next: MatchProjection, onSeen?: (revision: number) => void) {
      if (!history.length || feedback.reduced()) {
        screen.update(next, false);
        return;
      }
      const previous = view;
      const previousResult = result;
      const previousNavigation = navigation;
      const interrupted = () => disposed || document.hidden ||
        document.documentElement.hasAttribute("data-discord-collapsed");
      replaying = true;
      skipReplay = false;
      main.inert = true;
      replayControls.hidden = false;
      navigate({ type: "tab", tab: "Board", closeMenu: true });
      try {
        view = history[0];
        result = view.results?.at(-1);
        render();
        await new Promise<void>((resolve) => requestAnimationFrame(() => resolve()));
        for (const frame of [...history.slice(1), next]) {
          if (interrupted() || skipReplay) break;
          const seenFrame = view.results?.at(-1)?.frame ?? -1;
          const changes = frame.results?.filter(({ frame }) => frame > seenFrame) ?? [];
          for (const entry of changes) {
            if (interrupted() || skipReplay) break;
            highlightResult(main, entry);
            await animateResult(main, effects, entry, [], null, { quick: true });
          }
          if (interrupted() || skipReplay) break;
          view = frame;
          result = frame.results?.at(-1);
          render();
          if (frame !== next && onSeen) {
            await new Promise<void>((resolve) => requestAnimationFrame(() => requestAnimationFrame(() => resolve())));
            if (!interrupted()) onSeen(frame.revision);
          }
        }
      } finally {
        view = previous;
        result = previousResult;
        navigation = previousNavigation;
        replaying = false;
        main.inert = false;
        replayControls.hidden = true;
        if (!disposed && !document.hidden) {
          if (next.revision === view?.revision) render();
          else screen.update(next, false);
        }
      }
    },
  };
  return screen;
}
