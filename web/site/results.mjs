import { button, element as h, panel } from "./ui.mjs";

export function resultPanel(result, inspect, openLog, scores) {
  if (!result) return null;
  const sites = [
    ...new Set(
      result.changes.flatMap((change) =>
        [change.from, change.site, ...(change.payment ?? [])].filter(Boolean),
      ),
    ),
  ];
  const lines = result.text.trim().split("\n").filter(Boolean);
  return panel(
    "Latest result",
    h(
      "ul",
      { class: "result-lines" },
      lines.map((line) => h("li", {}, line)),
    ),
    result.changes
      .filter((change) => change.dice)
      .map(({ dice, site }) =>
        h(
          "p",
          { class: "result-dice" },
          `${site} · Dice ${dice.join(" and ")}`,
        ),
      ),
    result.changes
      .filter((change) => change.payment?.length)
      .map((change) =>
        h(
          "p",
          { class: "muted" },
          (change.kind === "compile"
            ? "Compilation pieces"
            : "License payment") +
            " · " +
            change.payment.join(", "),
        ),
      ),
    scores?.length
      ? h("p", { class: "result-score" }, scores.join(" · "))
      : null,
    h(
      "div",
      { class: "choice-row" },
      sites.map((site) => button("Inspect " + site, () => inspect(site))),
      button("View event in log", openLog),
    ),
  );
}

export function feedbackSettings() {
  const key = "sudo.feedback";
  const defaults = { motion: "system", audio: false, volume: 0.28 };
  let values;
  try {
    values = { ...defaults, ...JSON.parse(localStorage.getItem(key) ?? "{}") };
  } catch {
    values = { ...defaults };
  }
  if (!["system", "full", "reduced"].includes(values.motion))
    values.motion = "system";
  values.volume = Number.isFinite(values.volume)
    ? Math.max(0, Math.min(1, values.volume))
    : defaults.volume;
  return {
    values,
    update(part) {
      Object.assign(values, part);
      try {
        localStorage.setItem(key, JSON.stringify(values));
      } catch {
        /* Storage may be disabled. */
      }
    },
    reduced: () =>
      values.motion === "reduced" ||
      (values.motion === "system" &&
        matchMedia("(prefers-reduced-motion: reduce)").matches),
  };
}

export function highlightResult(root, result, reduced) {
  const node = (site) =>
    root.querySelector(`[data-node="${CSS.escape(site)}"]`);
  if (!reduced && result?.changes.some((change) => change.kind === "turn"))
    root
      .querySelector(".turn-head")
      ?.animate?.(
        [{ filter: "brightness(1.35)" }, { filter: "brightness(1)" }],
        { duration: 350 },
      );
  if (!reduced)
    root.querySelector(".result-score")?.animate?.(
      [
        { transform: "translateY(3px)", opacity: 0.5 },
        { transform: "none", opacity: 1 },
      ],
      { duration: 320 },
    );
  if (!reduced)
    for (const dice of root.querySelectorAll(".result-dice"))
      dice.animate?.(
        [
          { transform: "translateY(4px)", opacity: 0.6 },
          { transform: "none", opacity: 1 },
        ],
        { duration: 300, easing: "ease-out" },
      );
  for (const change of result?.changes ?? []) {
    if (!change.site) continue;
    const site = node(change.site);
    if (!site) continue;
    site.classList.add("result-site");
    if (reduced || !site.animate) continue;
    site.animate(
      [{ filter: "brightness(1.45)" }, { filter: "brightness(1)" }],
      { duration: 430 },
    );
    if (change.kind === "move" && change.from) {
      const source = node(change.from)?.getBoundingClientRect();
      const dest = site.getBoundingClientRect();
      if (!source) continue;
      const marker = h(
        "span",
        {
          class: "move-spark",
          "aria-hidden": "true",
          style: `left:${dest.left + dest.width / 2}px;top:${dest.top + dest.height / 2}px`,
        },
        String(change.count),
      );
      document.body.append(marker);
      const motion = marker.animate(
        [
          {
            transform: `translate(${source.left + source.width / 2 - dest.left - dest.width / 2}px,${source.top + source.height / 2 - dest.top - dest.height / 2}px)`,
            opacity: 0.85,
          },
          { transform: "translate(0,0)", opacity: 0 },
        ],
        { duration: 330, easing: "ease-out" },
      );
      motion.finished.then(
        () => marker.remove(),
        () => marker.remove(),
      );
    }
  }
}

export function resultCue(view, previous, result) {
  if (view.winner && !previous.winner) return "victory";
  if (
    view.response?.responder === view.seat &&
    (previous.response?.responder !== view.seat ||
      previous.response?.step !== view.response.step ||
      previous.response?.node !== view.response.node)
  )
    return "response";
  if (result?.changes.some((change) => ["roll", "loss"].includes(change.kind)))
    return "battle";
  if (result?.changes.some((change) => ["move", "place"].includes(change.kind)))
    return "move";
  return null;
}
