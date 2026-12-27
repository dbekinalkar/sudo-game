import { element as h } from "./ui.mjs";
import { routeBetween } from "./routes.mjs";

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

export function abendNotice(result) {
  const abend = result?.changes.find((change) => change.kind === "abend");
  return abend
    ? h(
        "div",
        { class: "abend-notice" },
        h("strong", {}, "SYSTEM ABEND"),
        h(
          "p",
          {},
          `IBM lost ${abend.pointsLost} VP. Queue cleared. A replacement operator is required.`,
        ),
      )
    : null;
}

const clearing = (root, site) =>
  root.querySelector(`[data-node="${CSS.escape(site)}"]`);

export function highlightResult(root, result) {
  for (const change of result.changes)
    for (const site of [change.from, change.site, ...(change.payment ?? [])])
      if (site) clearing(root, site)?.classList.add("result-site");
}

function center(element) {
  if (!element) return null;
  const rect = element.getBoundingClientRect();
  return [rect.left + rect.width / 2, rect.top + rect.height / 2];
}

export function animateResult(
  root,
  layer,
  result,
  scores,
  phase,
  { preview = false } = {},
) {
  const animations = [];
  function marker(name, text, at, source, duration, delay = 0, path = []) {
    if (!at) return;
    const [x, y] = at;
    const [dx, dy] = source ? [source[0] - x, source[1] - y] : [0, 14];
    const badge = h(
      "span",
      {
        class: "event-marker " + name,
        style: `left:${x}px;top:${y}px`,
      },
      text,
    );
    layer.append(badge);
    const travel = path.length
      ? path.map(([left, top], i) => ({
          transform: `translate(-50%, -50%) translate(${left - x}px, ${top - y}px)`,
          opacity: 1,
          offset: (i / (path.length - 1)) * 0.55,
        }))
      : [
          {
            transform: `translate(-50%, -50%) translate(${dx}px, ${dy}px)`,
            opacity: 0.8,
          },
          { transform: "translate(-50%, -50%)", opacity: 1, offset: 0.38 },
        ];
    const movement = badge.animate(
      [
        ...travel,
        { transform: "translate(-50%, -50%)", opacity: 1, offset: 0.83 },
        { transform: "translate(-50%, -65%)", opacity: 0 },
      ],
      { duration, delay, fill: "both", easing: "ease-out" },
    );
    animations.push(
      movement.finished.then(
        () => badge.remove(),
        () => badge.remove(),
      ),
    );
  }

  const board = root.querySelector(".board-surface");
  const surface = board ?? root.querySelector(".tab-scroll");
  const bounds = surface?.getBoundingClientRect();
  const banner = bounds
    ? [bounds.left + bounds.width / 2, bounds.top + 20]
    : null;
  const area = center(board) ?? banner;
  const changes = result?.changes ?? [];
  const marked = new Set();
  let moves = 0;
  for (const change of changes) {
    const destination = change.site && center(clearing(root, change.site));
    if (["move", "link"].includes(change.kind) && destination) {
      const from = change.from && center(clearing(root, change.from));
      const map = root.querySelector(".network-map");
      const linked = map?.routeLinks?.some(
        ({ from, to }) =>
          (from === change.from && to === change.site) ||
          (to === change.from && from === change.site),
      );
      let ports = [];
      const duration = preview ? 650 : 1350;
      const delay = moves++ * 700;
      if (linked && from) {
        const boxes = [...map.querySelectorAll(".clearing")]
          .filter(
            (node) =>
              node.dataset.node !== change.from &&
              node.dataset.node !== change.site,
          )
          .map((node) => node.getBoundingClientRect());
        ports = routeBetween(
          clearing(root, change.from).getBoundingClientRect(),
          clearing(root, change.site).getBoundingClientRect(),
          boxes,
        );
        for (let i = 1; i < ports.length; i++) {
          const [x, y] = ports[i - 1];
          const dx = ports[i][0] - x;
          const dy = ports[i][1] - y;
          const segment = h("span", {
            class: "route-trace",
            style: `left:${x}px;top:${y}px;width:${Math.hypot(dx, dy)}px;transform:rotate(${Math.atan2(dy, dx)}rad)`,
          });
          layer.append(segment);
          const trace = segment.animate(
            [{ opacity: 0 }, { opacity: 1, offset: 0.18 }, { opacity: 0 }],
            {
              delay,
              duration,
              fill: "both",
              easing: "ease-out",
            },
          );
          animations.push(
            trace.finished.then(
              () => segment.remove(),
              () => segment.remove(),
            ),
          );
        }
      }
      marker(
        change.kind === "link" ? "place-marker" : "move-spark",
        change.kind === "link"
          ? "Link opened"
          : preview
            ? `First move · ${change.count}`
            : change.count
              ? `${change.count} moved`
              : "Worm moved",
        destination,
        change.kind === "link" ? null : from,
        duration,
        delay,
        change.kind === "move" && ports.length
          ? [from, ...ports, destination]
          : [],
      );
    } else if (change.kind === "roll" && change.dice) {
      marker(
        "result-dice dice-marker",
        `Dice · ${change.dice.join(" + ")}`,
        destination ?? area,
        null,
        1700,
      );
    } else if (change.kind === "abend") {
      marker(
        "abend-marker",
        `SYSTEM ABEND · ${change.pointsLost} VP lost`,
        area,
        null,
        2200,
      );
    } else if (["place", "loss", "compile"].includes(change.kind)) {
      const site = change.site ?? change.payment?.[0];
      const key = change.kind + "/" + site;
      if (marked.has(key)) continue;
      marked.add(key);
      const message = {
        place: "Piece placed",
        loss: "Pieces removed",
        compile: "Compiled",
      };
      marker(
        change.kind + "-marker",
        change.label ?? message[change.kind],
        (site && center(clearing(root, site))) ?? area,
        null,
        1350,
        change.kind === "loss" && changes.some((item) => item.kind === "roll")
          ? 950
          : 0,
      );
    }
  }
  const nextTurn = changes.some((change) => change.kind === "turn");
  if (scores.length || nextTurn || phase) {
    layer.querySelector(".score-marker, .turn-marker")?.remove();
    if (scores.length)
      marker("score-marker", scores.join(" · "), banner, null, 1550);
    else
      marker(
        "turn-marker",
        nextTurn ? "Next turn" : phase + " begins",
        banner,
        null,
        1100,
      );
  }
  return Promise.all(animations);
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
  if (
    result?.changes.some((change) =>
      ["roll", "loss", "abend"].includes(change.kind),
    )
  )
    return "battle";
  if (result?.changes.some((change) => ["move", "place"].includes(change.kind)))
    return "move";
  return null;
}
