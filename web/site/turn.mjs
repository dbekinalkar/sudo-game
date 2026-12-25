import { element as h, panel, titleCase } from "./ui.mjs";

const phases = ["Init", "Run", "Sync"];
// Entries are ordered within each phase. An optional or conditional step can
// disappear from the authority's prompts without becoming a failed action.
const plans = {
  Microsoft: [
    [
      [
        "licenses",
        "Collect licenses",
        "Required",
        "Place one license per License Generator, limited by supply.",
      ],
    ],
    [
      [
        "compile",
        "Compile",
        "Optional",
        "Activate Build Servers for a matching card cost.",
      ],
      [
        "run",
        "Take actions",
        "Optional",
        "March, battle, build, roll out, or issue licenses. Root cards can buy extra actions.",
      ],
    ],
    [
      [
        "draw",
        "Draw",
        "Automatic",
        "Draw one plus your uncovered draw bonuses.",
      ],
      [
        "discard",
        "Discard to five",
        "If needed",
        "Choose cards to discard if your hand exceeds five.",
      ],
    ],
  ],
  IBM: [
    [
      [
        "request",
        "Request Job",
        "If needed",
        "Draw one card if your hand is empty.",
      ],
      [
        "submit",
        "Submit Jobs",
        "Required",
        "Queue one or two cards. At most one may be Root.",
      ],
      [
        "cold-start",
        "Cold Start",
        "If needed",
        "If no Mainframe remains, choose an eligible clearing for your replacement.",
      ],
    ],
    [
      [
        "compile",
        "Compile",
        "Optional",
        "Activate Mainframes to pay matching compile costs. Pass to start Run Jobs.",
      ],
      [
        "jobs",
        "Run Jobs",
        "Required",
        "Work left to right through Recruit, Move, Battle, and Build. A blocked job triggers System ABEND.",
      ],
      [
        "operator",
        "Replace operator",
        "If ABEND",
        "After losing points and clearing the queue, choose a replacement System Operator.",
      ],
    ],
    [
      [
        "score",
        "Score Mainframes",
        "Automatic",
        "Score for your Mainframe track.",
      ],
      [
        "draw",
        "Draw",
        "Automatic",
        "Draw one plus your uncovered draw bonuses.",
      ],
      [
        "discard",
        "Discard to five",
        "If needed",
        "Choose cards to discard if your hand exceeds five.",
      ],
    ],
  ],
  GNU: [
    [
      [
        "install",
        "Clean Install / Distribute",
        "Optional",
        "Spend matching Repo source cards to install or distribute.",
      ],
    ],
    [
      [
        "run",
        "Compile / Commit / Train",
        "Optional",
        "Compile with your network, commit cards to the Repo, or spend a card to train a Maintainer.",
      ],
    ],
    [
      [
        "maintainers",
        "Maintainer actions",
        "Optional",
        "Move, battle, recruit, or organize using your available Maintainer actions.",
      ],
      [
        "draw",
        "Draw",
        "Automatic",
        "Draw one plus your uncovered draw bonuses.",
      ],
      [
        "discard",
        "Discard to five",
        "If needed",
        "Choose cards to discard if your hand exceeds five.",
      ],
    ],
  ],
  Worm: [
    [
      [
        "refresh",
        "Refresh modules",
        "If needed",
        "Choose which modules to refresh when the engine asks.",
      ],
      [
        "hop",
        "Hop",
        "Optional",
        "Move to an eligible clearing or off-grid region.",
      ],
    ],
    [
      [
        "run",
        "Move, scan, and act",
        "Optional",
        "Run subroutines, battle, aid another faction, or use your profile ability.",
      ],
    ],
    [
      [
        "reboot",
        "Reboot",
        "If off-grid",
        "Return damaged modules when eligible.",
      ],
      [
        "draw",
        "Draw",
        "Automatic",
        "Draw one plus your ready Data Cache bonuses.",
      ],
      [
        "discard",
        "Discard to five",
        "If needed",
        "Choose cards to discard if your hand exceeds five.",
      ],
      [
        "trim",
        "Check module capacity",
        "If needed",
        "Remove modules above your RAM limit.",
      ],
    ],
  ],
  Virus: [
    [
      [
        "target",
        "Target suit / empty Log",
        "Automatic",
        "Resolve the target state and the previous turn's Log.",
      ],
      [
        "raid",
        "Raid / convert",
        "Optional",
        "Raid, convert, or replace pieces as permitted.",
      ],
    ],
    [
      [
        "run",
        "Infect / replicate / score / store",
        "Optional",
        "Spend or reveal cards and use Samples as required.",
      ],
    ],
    [
      [
        "return",
        "Return revealed cards",
        "Automatic",
        "Restore this turn's revealed cards to your hand.",
      ],
      [
        "compile",
        "Compile",
        "Optional",
        "Use eligible infected hosts matching the Target Suit.",
      ],
      [
        "draw",
        "Draw",
        "Automatic",
        "Draw one plus your uncovered draw bonuses.",
      ],
      [
        "discard",
        "Discard to five",
        "If needed",
        "Choose cards to discard if your hand exceeds five.",
      ],
    ],
  ],
};

const operators = {
  compiler: ["Recruit · Move", "Ignore Legacy Overhead when compiling."],
  provisioning: ["Recruit · Battle", "Recruit two processes instead of one."],
  strike: ["Move · Battle", "Deal one extra hit when attacking."],
  salvage: [
    "Move · Build",
    "Score one extra point when you remove at least one enemy service or token in battle.",
  ],
};

let helpId = 0;

export function info(title, description, popup = false) {
  if (!description) return null;
  if (popup) {
    const id = "term-help-" + ++helpId;
    const trigger = h(
      "button",
      {
        type: "button",
        class: "term-help-trigger",
        "aria-label": "Info: " + title,
        "data-help": title,
        popovertarget: id,
      },
      "i",
    );
    return h(
      "span",
      { class: "term-help" },
      trigger,
      h(
        "section",
        {
          id,
          class: "term-popover",
          popover: "auto",
          onbeforetoggle: (event) => {
            if (event.newState !== "open") return;
            const bounds = trigger.getBoundingClientRect();
            const dock = trigger.closest(".map-dock")?.getBoundingClientRect();
            if (dock?.left >= 268) {
              event.currentTarget.style.left = dock.left - 260 + "px";
              event.currentTarget.style.top =
                Math.max(12, Math.min(bounds.top - 8, innerHeight - 176)) +
                "px";
              event.currentTarget.style.bottom = "auto";
              return;
            }
            const left = Math.max(
              12,
              Math.min(bounds.right - 248, innerWidth - 260),
            );
            const below = innerHeight - bounds.bottom;
            event.currentTarget.style.left = left + "px";
            event.currentTarget.style.top =
              below >= 144 ? bounds.bottom + 8 + "px" : "auto";
            event.currentTarget.style.bottom =
              below < 144 ? innerHeight - bounds.top + 8 + "px" : "auto";
          },
        },
        h("strong", {}, title),
        h("p", {}, description),
      ),
    );
  }
  return h(
    "details",
    {
      class: "inline-help",
      onkeydown: (event) => {
        if (event.key !== "Escape" || !event.currentTarget.open) return;
        event.preventDefault();
        event.currentTarget.open = false;
        event.currentTarget.querySelector("summary").focus();
      },
    },
    h(
      "summary",
      {
        "aria-label": "Info: " + title,
        "data-help": title,
      },
      "i",
    ),
    h("p", {}, description),
  );
}

export function operatorCards(view, options, choose) {
  const available = options
    ? new Set(options.map((option) => option.value))
    : null;
  return h(
    "div",
    { class: "operator-list" },
    Object.entries(operators).map(([id, [jobs, effect]]) =>
      h(
        "section",
        { class: "operator-card" },
        h(
          "h3",
          {},
          titleCase(id),
          view.ibm?.operator === id ? " · Current" : "",
        ),
        h("p", { class: "muted" }, "System jobs · " + jobs),
        h("p", {}, effect),
        available
          ? h(
              "button",
              {
                type: "button",
                "data-next-option": available.has(id) ? id : null,
                disabled: !available.has(id),
                onclick: () => choose(id),
              },
              available.has(id) ? "Choose " + titleCase(id) : "Unavailable",
            )
          : null,
      ),
    ),
  );
}

export function turnSheet(view) {
  const faction = view.players[view.active - 1].faction;
  const plan = plans[faction];
  if (!plan) return null;
  const current = phases.indexOf(view.phase);
  return panel(
    faction + " turn sheet",
    h(
      "div",
      { class: "turn-sheet" },
      plan.map((steps, phase) => {
        const activeIndex =
          phase === current ? steps.findIndex(([id]) => id === view.step) : -1;
        return h(
          "section",
          {
            class:
              phase === current ? "sheet-phase active-sheet" : "sheet-phase",
          },
          h("h3", {}, phases[phase]),
          h(
            "ol",
            {},
            steps.map(([key, title, kind, detail], index) => {
              const active =
                phase === current && key === view.step && !view.winner;
              const passed =
                phase < current || (phase === current && activeIndex > index);
              const conditionalSkipped =
                passed && (view.skippedSteps ?? []).includes(key);
              return h(
                "li",
                {
                  class: active
                    ? "sheet-current"
                    : passed
                      ? "sheet-past"
                      : null,
                  "aria-current": active ? "step" : null,
                },
                h(
                  "div",
                  { class: "sheet-row" },
                  h("span", {}, title),
                  h(
                    "small",
                    {},
                    active
                      ? view.response
                        ? "Waiting · " + view.response.step
                        : "Current"
                      : conditionalSkipped
                        ? "Skipped"
                        : passed
                          ? kind === "Required" || kind === "Automatic"
                            ? "Complete"
                            : kind + " · Earlier"
                          : kind,
                  ),
                  info(title, detail),
                ),
                active && view.response
                  ? h(
                      "p",
                      { class: "muted" },
                      `Clearing ${view.response.node} · ${view.players[view.response.responder - 1].faction} responds`,
                    )
                  : null,
              );
            }),
          ),
        );
      }),
    ),
  );
}
