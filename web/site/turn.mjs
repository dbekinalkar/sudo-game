import { turnPlans, operators } from "./descriptions.mjs";
import { element as h, panel, titleCase } from "./ui.mjs";

const phases = ["Init", "Run", "Sync"];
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
    toggleInfo(trigger, popup, typeof description === "function" ? description : null);
  });
  return h("span", { class: "term-help" }, trigger, popup);
}

export function toggleInfo(trigger, popup, content) {
  if (popup.matches(":popover-open")) {
    popup.hidePopover();
    return;
  }
  if (content && popup.childNodes.length === 1) popup.append(content());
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
  return turnPlans[faction === "Worm 2" ? "Worm" : faction]?.[
    phases.indexOf(view.phase)
  ]?.find(([step]) => step === view.step)?.[1];
}

export function turnSheet(view, { seat, faction }, suppliedPlan, overview) {
  const plan = suppliedPlan ?? turnPlans[faction === "Worm 2" ? "Worm" : faction];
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
