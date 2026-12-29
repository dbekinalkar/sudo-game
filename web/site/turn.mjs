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
  SpaceX: [
    [
      [null, "Compile", "Optional", "Activate ground stations to pay matching compile costs."],
      [null, "Reinforce", "Choose one", "Place one process at each StarShield station."],
      [null, "Reconnect", "Choose one", "Flip any number of StarShield stations to StarLink. The faction that rules each flipped station draws a card."],
    ],
    [
      [null, "Take up to 3 actions", null, "Combine Deploy and Escalate in any order."],
      [null, "Deploy", "Optional", "Move into a clearing from any number of adjacent clearings, once each. Then you may battle there or place a StarLink if you rule the clearing and it has no station."],
      [null, "Escalate", "Optional", "Flip a StarLink to StarShield or place a StarShield on the backbone or at a SpaceX process. Recruit at each StarShield, then discard a random card if you have one."],
    ],
    [
      [null, "Retaliate", "Required", "Battle at each StarShield station where you can start a battle."],
      [null, "Uplink", "Optional", "Spend one card to score one point per StarLink matching its suit. You cannot score the Orbital suit."],
      [null, "Draw and discard", "Required", "Draw one card plus one more with 2–3 StarLinks, two more with 4–7, or three more with 8 or more. Discard down to five cards."],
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

export function info(title, description) {
  if (!description) return null;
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
  const popup = h(
    "section",
    {
      id,
      class: "term-popover",
      popover: "auto",
      "aria-label": title,
      onkeydown: (event) => {
        if (event.key !== "Escape") return;
        event.preventDefault();
        popup.hidePopover();
        trigger.focus({ preventScroll: true });
      },
    },
    h("strong", {}, title),
    typeof description === "string"
      ? h("p", {}, description)
      : typeof description === "function"
        ? null
        : description,
  );
  trigger.addEventListener("click", (event) => {
    event.preventDefault();
    if (popup.matches(":popover-open")) {
      popup.hidePopover();
      return;
    }
    if (typeof description === "function" && popup.childNodes.length === 1)
      popup.append(description());
    popup.style.removeProperty("--popup-top");
    popup.showPopover({ source: trigger });
    const anchor = trigger.getBoundingClientRect();
    const { width, height } = popup.getBoundingClientRect();
    const rail = trigger.closest(".map-dock")?.getBoundingClientRect();
    const left =
      rail && rail.left >= width + 20
        ? rail.left - width - 8
        : anchor.left >= width + 20
          ? anchor.left - width - 8
          : anchor.right + 8;
    popup.style.left =
      Math.max(12, Math.min(left, innerWidth - width - 12)) + "px";
    popup.style.setProperty(
      "--popup-top",
      Math.max(12, Math.min(anchor.top, innerHeight - height - 12)) + "px",
    );
  });
  return h("span", { class: "term-help" }, trigger, popup);
}

export function operatorCards(view, options, choose, busy = false) {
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
                "data-next-option": available.has(id) && !busy ? id : null,
                "data-choice-state": available.has(id)
                  ? "selectable"
                  : "unavailable",
                disabled: busy || !available.has(id),
                onclick: () => choose(id),
              },
              available.has(id) ? "Choose " + titleCase(id) : "Unavailable",
            )
          : null,
      ),
    ),
  );
}

export function currentStep(view) {
  const faction = view.players[view.active - 1].faction;
  return plans[faction === "Worm 2" ? "Worm" : faction]?.[
    phases.indexOf(view.phase)
  ]?.find(([step]) => step === view.step)?.[1];
}

export function turnSheet(view, { seat, faction }, suppliedPlan, overview) {
  const plan = suppliedPlan ?? plans[faction === "Worm 2" ? "Worm" : faction];
  if (!plan) return null;
  const current =
    seat === view.active && !view.winner ? phases.indexOf(view.phase) : -1;
  const response =
    view.response &&
    h(
      "p",
      { class: "muted" },
      [
        view.response.node && `Clearing ${view.response.node}`,
        `${view.players[view.response.responder - 1].faction} responds`,
      ].filter(Boolean).join(" · "),
    );
  return panel(
    faction + " turn sheet",
    overview ? h("p", {}, overview) : null,
    h(
      "div",
      { class: "turn-sheet" },
      plan.map((steps, phase) => {
        const activeIndex =
          phase === current ? steps.findIndex(([id]) => id && id === view.step) : -1;
        return h(
          "section",
          {
            class:
              phase === current ? "sheet-phase active-sheet" : "sheet-phase",
          },
          h(
            "h3",
            { "aria-current": phase === current && activeIndex < 0 ? "step" : null },
            phases[phase],
          ),
          h(
            "ol",
            {},
            steps.map(([key, title, kind, detail], index) => {
              const active = index === activeIndex;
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
                  kind || active
                    ? h(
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
                      )
                    : null,
                  info(title, detail),
                ),
                active ? response : null,
              );
            }),
          ),
          phase === current && activeIndex < 0 ? response : null,
        );
      }),
    ),
  );
}
