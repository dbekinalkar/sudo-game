import { element as h } from "./ui.mts";
import { routeBetween } from "./routes.mts";
import type { Point } from "./routes.mts";

type Feedback = { motion: "system" | "full" | "reduced"; audio: boolean; volume: number };
type ResultChange = { kind: string; from?: string; site?: string; payment?: string[]; label?: string; dice?: number[]; count?: number; pointsLost?: number };
export type MatchResult = { frame: number; text: string; changes: ResultChange[] };
type ResultView = { seat: number; winner?: number | null; response?: { responder: number; step: string; node?: string } | null };
type RouteMap = HTMLElement & { routeLinks?: ReadonlyArray<{ from: string; to: string }> };

export function feedbackSettings() {
  const key = "sudo.feedback";
  const defaults: Feedback = { motion: "system", audio: false, volume: 0.28 };
  let values: Feedback;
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
    update(part: Partial<Feedback>) {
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

const clearing = (root: Element, site: string) =>
  root.querySelector(`[data-node="${CSS.escape(site)}"]`);

export function highlightResult(root: Element, result: MatchResult) {
  for (const node of root.querySelectorAll(".result-site"))
    node.classList.remove("result-site");
  for (const change of result.changes)
    for (const site of [change.from, change.site, ...(change.payment ?? [])])
      if (site) clearing(root, site)?.classList.add("result-site");
}

function center(element: Element | null): Point | null {
  if (!element) return null;
  const rect = element.getBoundingClientRect();
  return [rect.left + rect.width / 2, rect.top + rect.height / 2];
}

export function animateResult(
  root: HTMLElement,
  layer: HTMLElement,
  result: Pick<MatchResult, "changes"> | null | undefined,
  scores: readonly string[],
  phase: string | null | undefined,
  { preview = false, quick = false } = {},
) {
  const pace = quick ? 0.4 : 1;
  const animations: Promise<void>[] = [];
  function marker(name: string, text: string, at: Point | null, source: Point | null, duration: number, delay = 0, path: Point[] = []) {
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
      { duration: duration * pace, delay: delay * pace, fill: "both", easing: "ease-out" },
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
  const banner: Point | null = bounds
    ? [bounds.left + bounds.width / 2, bounds.top + 20]
    : null;
  const area = center(board) ?? banner;
  const changes = result?.changes ?? [];
  const marked = new Set();
  let moves = 0;
  for (const change of changes) {
    const destination = change.site ? center(clearing(root, change.site)) : null;
    if (["move", "link"].includes(change.kind) && destination) {
      const from = change.from ? center(clearing(root, change.from)) : null;
      const map = root.querySelector<RouteMap>(".network-map");
      const linked = map?.routeLinks?.some(
        ({ from, to }) =>
          (from === change.from && to === change.site) ||
          (to === change.from && from === change.site),
      );
      let ports: Point[] = [];
      const duration = preview ? 650 : 1350;
      const delay = moves++ * 700;
      const fromNode = change.from ? clearing(root, change.from) : null;
      const toNode = change.site ? clearing(root, change.site) : null;
      if (linked && from && fromNode && toNode && map) {
        const boxes = [...map.querySelectorAll<HTMLElement>(".clearing")]
          .filter(
            (node) =>
              node.dataset.node !== change.from &&
              node.dataset.node !== change.site,
          )
          .map((node) => node.getBoundingClientRect());
        ports = routeBetween(
          fromNode.getBoundingClientRect(),
          toNode.getBoundingClientRect(),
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
              delay: delay * pace,
              duration: duration * pace,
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
        change.kind === "move" && from && ports.length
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
    } else if ((change.kind === "place" || change.kind === "loss" || change.kind === "compile")) {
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
        (site ? center(clearing(root, site)) : null) ?? area,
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

export function resultCue(view: ResultView, previous: ResultView, result: MatchResult | null | undefined) {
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
