import { button, element as h, field, panel, titleCase } from "./ui.mjs";
import {
  cardRule,
  cardTile,
  factionGuide,
  rules,
  suitClass,
} from "./rules.mjs";
import { mapPanel, mark, seatClass } from "./board.mjs";

const tabs = ["Board", "Faction", "Hand", "Players", "Log", "Help"];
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
  use: "Use an effect",
};
const label = (command) =>
  names[command] ?? titleCase(command.replaceAll("-", " "));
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

function history(view, full) {
  const lines = view.log.trim().split("\n").filter(Boolean);
  const groups = [];
  for (const line of lines) {
    if (/began a turn\./.test(line) || !groups.length) groups.push([]);
    groups.at(-1).push(line);
  }
  const initialTurn = groups[0]?.[0]?.includes("began a turn") ? 1 : 0;
  if (full)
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
  return panel(
    "Recent events",
    lines.length
      ? h(
          "ol",
          { class: "log-list" },
          lines.slice(-4).map((line) => h("li", {}, line)),
        )
      : h("p", {}, "No events yet."),
  );
}

function turnStrip(view) {
  const active = view.players[view.active - 1];
  return h(
    "section",
    { class: "turn-strip", "aria-label": "Turn progress" },
    h(
      "div",
      { class: "turn-head" },
      h(
        "strong",
        { class: seatClass(active.seat) },
        `${mark(active.seat)} ${active.faction}`,
      ),
      h(
        "span",
        {},
        view.turn ? `Round ${view.round} · Turn ${view.turn}` : "Setup",
      ),
      h(
        "span",
        { class: "phase-track" },
        phases.map((phase) =>
          h(
            "span",
            {
              class: phase === view.phase ? "current-phase" : null,
              "aria-current": phase === view.phase ? "step" : null,
            },
            phase,
          ),
        ),
      ),
      h(
        "span",
        { class: "muted" },
        view.phase && view.actionsSpent != null
          ? (view.progress ??
              (view.ibm?.running && active.faction === "IBM"
                ? view.response
                  ? "Job resolving"
                  : view.ibm.next
                    ? "Job queue · " + view.ibm.next
                    : "Queue complete"
                : `Actions ${view.actionsSpent}/${view.actionLimit}`))
          : null,
      ),
    ),
    h(
      "ul",
      { class: "match-scores" },
      view.players.map((player) =>
        h(
          "li",
          { class: seatClass(player.seat) },
          `${mark(player.seat)} ${player.faction}${player.seat === view.seat ? " · You" : ""} · ${player.scoreRemoved ? "Marker removed" : player.score + " VP"}`,
        ),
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
      ? h(
          "p",
          { class: "queue-context" },
          `${titleCase(queue.lastColumn)} job ${queue.lastIndex} → Battle at ${view.response.node} → ${view.players[view.response.responder - 1].faction} responds`,
        )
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
                  { class: suitClass(job.suit) },
                  `${job.index} · ${job.suit} · ${resolving ? "Resolving" : job.done ? "Done" : "Queued"}`,
                );
              }),
          ),
        ),
      ),
    ),
  );
}

function opponent(view, rival, choose) {
  const player = view.players[rival - 1];
  const sites = view.nodes.filter(
    (n) => n.processes[rival - 1] || n.slots.some((s) => s?.owner === rival),
  );
  return [
    panel(
      "Players",
      h(
        "div",
        { class: "choice-row" },
        view.players.map((p) =>
          button(`${mark(p.seat)} ${p.faction}`, () => choose(p.seat), {
            class: seatClass(p.seat),
            "data-rival": p.seat,
            "aria-pressed": String(p.seat === rival),
          }),
        ),
      ),
    ),
    panel(
      `${player.faction} · Public board`,
      h(
        "p",
        {},
        `${player.scoreRemoved ? "Score marker removed" : player.score + " VP"} · ${player.handCount} cards in hand · ${sites.reduce((sum, n) => sum + n.processes[rival - 1], 0)} processes deployed`,
      ),
      player.reserve != null
        ? h("p", {}, `${player.reserve} licenses in reserve`)
        : null,
      player.repoCount != null
        ? h(
            "p",
            {},
            `${player.repoCount} source cards · ${player.maintainers} Maintainers`,
          )
        : null,
      player.processReserve != null
        ? h("p", {}, `${player.processReserve} processes in reserve`)
        : null,
      player.samples != null ? h("p", {}, `${player.samples} Samples`) : null,
      player.pawn
        ? h(
            "p",
            {},
            `Worm pawn at ${player.pawn} · ${titleCase(player.profile)} profile`,
          )
        : null,
      h("h3", {}, "Deployed pieces"),
      sites.length
        ? h(
            "ul",
            { class: "compact-list" },
            sites.map((node) =>
              h(
                "li",
                {},
                `${node.id} · ${node.processes[rival - 1]} processes${node.ruler === rival ? " · Rules" : ""}${node.slots
                  .filter((s) => s?.owner === rival)
                  .map(
                    (s) => " · " + s.name + (s.activated ? " (activated)" : ""),
                  )
                  .join("")}`,
              ),
            ),
          )
        : h("p", {}, "No pieces deployed."),
      h("h3", {}, "Public effects"),
      player.effects.length
        ? h(
            "div",
            { class: "card-grid" },
            player.effects.map((card) => cardTile(card)),
          )
        : h("p", {}, "No public effects in play."),
    ),
    player.faction === "IBM" ? queuePanel(view) : null,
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

export function createMatchScreen(root, submit, requestChoices) {
  root.classList.add("match-app");
  const live = h("p", {
    class: "screen-reader",
    role: "status",
    "aria-live": "polite",
  });
  const main = h("div", { class: "match-shell" });
  root.replaceChildren(live, main);
  let view, selected, rival, draft, boardObserver, notice;
  let tab = "Board",
    mode = "graph",
    overlay = "pieces",
    actions = [];
  let sending = false,
    epoch = 0,
    promptKey = "";
  const focus = (selector) => main.querySelector(selector)?.focus();

  function selectTab(name) {
    tab = name;
    render();
    focus(`[data-tab="${name}"]`);
  }

  function selectNode(id) {
    selected = id;
    const option = draft?.choices?.options.find((option) => option.site === id);
    if (option) chooseOption(option.value);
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
    activeDraft.choices = null;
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
      activeDraft.choices = reply;
    } catch (error) {
      if (id !== epoch) return;
      notice = error.message;
    } finally {
      if (id === epoch && draft === activeDraft) {
        activeDraft.loading = false;
        render();
        focus("[data-next-option], [data-submit-choice]");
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
      choices: null,
    };
    notice = "";
    await queryDraft();
  }

  function chooseOption(value) {
    if (
      sending ||
      !draft?.choices?.options.some((option) => option.value === value)
    )
      return;
    draft.labels.push(
      draft.choices.options.find((option) => option.value === value).label,
    );
    draft.prefix.push(value);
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

  function decisions() {
    const battle = view.battle;
    const response = view.response;
    const waiting = response && response.responder !== view.seat;
    const title = response
      ? `Battle at ${response.node} · ${response.step}`
      : view.commands.startsWith("Waiting")
        ? view.commands
        : view.phase
          ? `${view.phase} actions`
          : "Setup";
    const job =
      response &&
      view.ibm?.running &&
      view.ibm.lastColumn &&
      view.players[view.active - 1].faction === "IBM"
        ? h(
            "p",
            { class: "queue-context" },
            `${view.ibm.lastColumn} job ${view.ibm.lastIndex} · ${view.players[response.responder - 1].faction} responds`,
          )
        : null;
    const description = response
      ? h(
          "p",
          {},
          waiting
            ? `Waiting for ${view.players[response.responder - 1].faction} to respond.`
            : battle
              ? "Your response. Play a legal card or pass."
              : "Your choice is required to continue.",
        )
      : null;
    if (draft) {
      const answer = draft.choices;
      const card = view.hand.find(
        (card) => String(card.id) === draft.prefix[0],
      );
      return panel(
        label(draft.command),
        description,
        job,
        draft.command === "end" && view.phase === "Run"
          ? h(
              "p",
              {},
              view.ibm?.running &&
                view.players[view.active - 1].faction === "IBM"
                ? "Finish the queue and continue to Sync."
                : `Continue to Sync · ${Math.max(0, view.actionLimit - view.actionsSpent)} unused actions.`,
            )
          : null,
        rules[label(draft.command)]
          ? h("p", { class: "muted" }, rules[label(draft.command)])
          : null,
        draft.prefix.length
          ? h("p", {}, `Selected · ${draft.labels.join(" → ")}`)
          : null,
        card &&
          ["compile", "interrupt", "submit", "use"].includes(draft.command)
          ? cardTile(card)
          : null,
        draft.loading
          ? h("p", { role: "status" }, "Finding legal choices…")
          : null,
        notice ? h("p", { role: "status" }, notice) : null,
        answer?.options.length ? h("h3", {}, answer.label) : null,
        h(
          "div",
          { class: "choice-row" },
          answer?.options.map((option) =>
            button(option.label, () => chooseOption(option.value), {
              "data-next-option": option.value,
              class: option.suit ? suitClass(option.suit) : null,
              disabled: sending,
            }),
          ) ?? [],
        ),
        answer?.complete
          ? button(
              "Confirm " + label(draft.command).toLowerCase(),
              () => play(draft.command, draft.prefix),
              {
                class: "primary",
                "data-submit-choice": true,
                disabled: sending,
              },
            )
          : null,
        answer && !answer.complete && !answer.options.length
          ? h("p", {}, "No legal choices in the current state.")
          : null,
        draft.prefix.length
          ? button("Back", () => {
              draft.prefix.pop();
              draft.labels.pop();
              void queryDraft();
            })
          : null,
        button("Cancel", () => {
          draft = null;
          ++epoch;
          render();
        }),
      );
    }
    return panel(
      title,
      description,
      job,
      battle?.responder === view.seat && !view.interrupts?.length
        ? h("p", { class: "muted" }, "No matching Interrupt in your hand.")
        : null,
      h(
        "div",
        { class: "action-list" },
        actions.map((command) =>
          button(
            label(command),
            () => {
              if (
                simple.has(command) &&
                (command !== "end" || view.phase !== "Run")
              ) {
                void requestChoices({
                  revision: view.revision,
                  command,
                  prefix: [],
                })
                  .then((result) => {
                    if (result.revision === view.revision && result.complete)
                      void play(command);
                  })
                  .catch((error) => {
                    notice = error.message;
                    render();
                  });
              } else void open(command);
            },
            {
              "data-open-action": command,
              disabled: sending,
              title: rules[label(command)] ?? null,
            },
          ),
        ),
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
                    ? button("Check compile choices", () =>
                        open("compile", [String(card.id)]),
                      )
                    : null,
                ),
              ),
            )
          : h("p", {}, "Your hand is empty."),
      );
    const activeQueue =
      view.ibm &&
      view.players[view.active - 1].faction === "IBM" &&
      view.phase === "Run";
    let content;
    if (tab === "Board") {
      const legal =
        draft?.choices?.options.flatMap((option) =>
          option.site ? [option.site] : [],
        ) ?? [];
      const { board, inspector } = mapPanel(
        view,
        selected,
        legal,
        mode,
        overlay,
        {
          pick: selectNode,
          toggleList: () => {
            mode = mode === "graph" ? "list" : "graph";
            render();
            focus("#board-mode");
          },
          toggleOverlay: () => {
            overlay = overlay === "pieces" ? "control" : "pieces";
            render();
            focus("#board-overlay");
          },
          observe: (target, draw) => {
            boardObserver = new ResizeObserver(draw);
            boardObserver.observe(target);
          },
        },
      );
      content = h(
        "div",
        { class: "match-workspace" },
        h("div", {}, board, activeQueue ? queuePanel(view) : null, hand()),
        h("aside", {}, decisions(), inspector, history(view, false)),
      );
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
            factionGuide(view.players[view.seat - 1].faction),
            view.players[view.seat - 1].faction === "IBM"
              ? queuePanel(view)
              : null,
            panel("Faction state", h("pre", {}, view.details)),
          ];
          break;
        case "Log":
          section = history(view, true);
          break;
        case "Help":
          section = panel(
            "Game reference",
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
        { class: "match-workspace" },
        h("div", {}, section),
        h("aside", {}, decisions()),
      );
    }
    main.dataset.revision = view.revision;
    main.replaceChildren(
      h(
        "header",
        { class: "match-nav" },
        turnStrip(view),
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
            button(name, () => selectTab(name), {
              id: `match-tab-${name}`,
              role: "tab",
              "data-tab": name,
              "aria-selected": String(tab === name),
              "aria-controls": "match-panel",
              tabindex: tab === name ? 0 : -1,
            }),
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
        view.winner ? outcome(view) : null,
        content,
      ),
    );
  }

  async function loadActions(revision) {
    try {
      const response = await requestChoices({ revision });
      if (view.revision !== revision) return;
      actions = response.actions;
      render();
    } catch (error) {
      if (view.revision === revision) {
        notice = error.message;
        render();
      }
    }
  }

  return {
    update(next) {
      if (next.revision === view?.revision) return;
      const key = next.response
        ? `${next.response.node}/${next.response.step}/${next.response.responder}`
        : next.commands;
      if (next.response && key !== promptKey) selected = next.response.node;
      view = next;
      selected ??= view.nodes[0].id;
      rival ??=
        view.players.find((player) => player.seat !== view.seat)?.seat ??
        view.seat;
      if (key !== promptKey) {
        live.textContent = view.response
          ? `${view.response.step} at ${view.response.node}. Seat ${view.response.responder} responds.`
          : view.winner
            ? `Match complete. Seat ${view.winner} wins.`
            : `Seat ${view.active} · ${view.phase ?? "Setup"}.`;
        promptKey = key;
      }
      actions = [];
      notice = "";
      render();
      void loadActions(view.revision);
      if (draft && !sending) void queryDraft();
    },
  };
}
