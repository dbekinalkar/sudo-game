import { landscapes } from "./positions.mjs";
import { factionForTerm, factionPattern } from "./assets/phrases.mts";
import { factionTone } from "./assets/icons.mts";
import { routeBetween } from "./routes.mts";
import type { Point } from "./routes.mts";
import type { Landscape } from "./positions.d.mts";
import { element as h } from "./ui.mts";

type FactionLabel = { faction: string };
type TextPart = string | { tag: "strong" | "span"; className: string; value: string };
type RouteKind = "open" | "closed" | "backbone" | "bridge" | "barrier";
type Link = { from: string; to: string; kind: RouteKind };

export function regionPosition(layout: Landscape, id: string, boundary: string[]): Point {
  // Campus F1's centroid lands inside the B1 clearing control.
  if (layout === landscapes.campus && id === "F1") return [34, 17];
  const points = boundary.map((site) => layout.points[site]).filter(Boolean);
  return points.length
    ? [
        points.reduce((sum, point) => sum + point[0], 0) / points.length,
        points.reduce((sum, point) => sum + point[1], 0) / points.length,
      ]
    : [50, 50];
}

const matchTerms = new RegExp(factionPattern.source + "|\\b(?:Init|Run|Sync)\\b", "gi");

export function matchTextParts(text: string, players: readonly FactionLabel[]) {
  const parts: TextPart[] = [];
  let offset = 0;
  for (const match of text.matchAll(matchTerms)) {
    const value = match[0];
    const word = value.toLowerCase().replace(/\s+/g, " ");
    if (["Init", "Run", "Sync"].includes(value)) {
      parts.push(text.slice(offset, match.index),
        { tag: "strong", className: "phase-keyword phase-" + word, value });
    } else {
      const seatFaction = players[Number(word.at(-1)) - 1]?.faction;
      const faction = factionForTerm.get(word) ?? (seatFaction ? factionTone(seatFaction) : null);
      if (!faction || faction === "unassigned") continue;
      parts.push(text.slice(offset, match.index),
        { tag: "span", className: "faction-text faction-" + faction, value });
    }
    offset = match.index + value.length;
  }
  return [...parts, text.slice(offset)];
}

export function decorateMatchText(root: HTMLElement, players: readonly FactionLabel[]) {
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  const entries: [Text, TextPart[]][] = [];
  while (walker.nextNode()) {
    const node = walker.currentNode;
    if (!(node instanceof Text) || node.parentElement?.closest("option, .faction-text, .phase-keyword, [data-react-pane]"))
      continue;
    const parts = matchTextParts(node.data, players);
    if (parts.length > 1) entries.push([node, parts]);
  }
  for (const [node, parts] of entries)
    node.replaceWith(...parts.map((part) => typeof part === "string"
      ? part : h(part.tag, { class: part.className }, part.value)));
}

const mapPadding = 10;
// Keep an Activity node's outer ripple clear of the map edge and nearby cards.
const activityPadding = 16;
const activityControlGap = 16;

// Leave a gap between controls even when their centers are clamped at the edge.
function spanForGap(a: number, b: number, edgeA: number, edgeB: number) {
  if (a === b) return Infinity;
  if (a > b) return spanForGap(b, a, edgeB, edgeA);
  const separation = edgeA + edgeB - 2 * activityPadding + activityControlGap;
  return Math.max(
    separation / (b - a),
    (separation + edgeA) / b,
    (separation + edgeB) / (1 - a),
    separation + edgeA + edgeB,
  );
}

function sizeMap(container: HTMLElement, viewport: HTMLElement) {
  const sites = [...container.querySelectorAll<HTMLElement>("[data-node]")].map((control) => {
    const position = control.closest<HTMLElement>(".clearing-cell") ?? control;
    const x = Number.parseFloat(position.style.getPropertyValue("--x")) / 100;
    const y = Number.parseFloat(position.style.getPropertyValue("--y")) / 100;
    const edgeX = control.offsetWidth / 2 + activityPadding;
    const edgeY = control.offsetHeight / 2 + activityPadding;
    position.style.setProperty("--edge-x", edgeX + "px");
    position.style.setProperty("--edge-y", edgeY + "px");
    return { x, y, edgeX, edgeY };
  });
  let width = Math.max(viewport.clientWidth, ...sites.map(({ edgeX }) => 2 * edgeX));
  let height = Math.max(viewport.clientHeight, ...sites.map(({ edgeY }) => 2 * edgeY));
  const gaps = sites.flatMap((a, i) => sites.slice(i + 1).map((b) => ({
    width: spanForGap(a.x, b.x, a.edgeX, b.edgeX),
    height: spanForGap(a.y, b.y, a.edgeY, b.edgeY),
  })));
  for (const gap of gaps) {
    // Prefer horizontal space when stacking a pair would require more room.
    if (gap.height > height && gap.width < gap.height)
      width = Math.max(width, gap.width);
  }
  for (const gap of gaps)
    if (gap.width > width) height = Math.max(height, gap.height);
  container.style.setProperty("--map-min-width", Math.ceil(width) + "px");
  container.style.setProperty("--map-min-height", Math.ceil(height) + "px");
}

export function drawBoard(canvas: HTMLCanvasElement, view: { links: readonly Link[] }, layout: Landscape) {
  const container = canvas.parentElement;
  if (!container) return;
  const viewport = container.closest<HTMLElement>(".map-viewport");
  if (viewport) sizeMap(container, viewport);
  const { width, height } = canvas.getBoundingClientRect();
  if (!width || !height) return;
  const scale = window.devicePixelRatio || 1;
  canvas.width = width * scale;
  canvas.height = height * scale;
  const ctx = canvas.getContext("2d");
  if (!ctx) return;
  const palette = getComputedStyle(canvas);
  const color = (name: string) => palette.getPropertyValue("--board-" + name).trim();
  const routes: Record<RouteKind, [string, number, number[]]> = {
    open: [color("route-open"), 2, []],
    closed: [color("route-closed"), 2, [7, 5]],
    backbone: [color("route-backbone"), 2, [2, 5]],
    bridge: [color("route-bridge"), 4, []],
    barrier: [color("route-barrier"), 4, [9, 3, 2, 3]],
  };
  const regionFill = color("region-fill");
  const regionLine = color("region-line");
  const regionLabel = color("region-label");
  ctx.scale(scale, scale);
  const point = (id: string): Point => [
    (layout.points[id][0] / 100) * width,
    (layout.points[id][1] / 100) * height,
  ];
  for (const [id, boundary] of layout.regions) {
    if (boundary.some((site) => !layout.points[site])) continue;
    ctx.beginPath();
    for (const [i, site] of boundary.entries()) {
      const [x, y] = point(site);
      if (i === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    }
    ctx.closePath();
    ctx.fillStyle = regionFill;
    ctx.strokeStyle = regionLine;
    ctx.fill();
    ctx.stroke();
    ctx.fillStyle = regionLabel;
    ctx.font = "11px monospace";
    const [x, y] = regionPosition(layout, id, boundary);
    ctx.fillText(id, x * width / 100, y * height / 100);
  }
  const origin = canvas.getBoundingClientRect();
  if (!viewport)
    for (const control of container.querySelectorAll<HTMLElement>(".clearing")) {
      control.parentElement?.style.setProperty(
        "--edge-x",
        control.offsetWidth / 2 + mapPadding + "px",
      );
      control.parentElement?.style.setProperty(
        "--edge-y",
        control.offsetHeight / 2 + mapPadding + "px",
      );
    }
  const boxes = new Map(
    [...container.querySelectorAll<HTMLElement>(".clearing[data-node]")].map(
      (control) => {
        const r = control.getBoundingClientRect();
        return [
          control.dataset.node,
          {
            left: r.left - origin.left,
            right: r.right - origin.left,
            top: r.top - origin.top,
            bottom: r.bottom - origin.top,
          },
        ];
      },
    ),
  );
  for (const edge of view.links) {
    const kind = linkKind(edge, layout);
    const from = boxes.get(edge.from),
      to = boxes.get(edge.to);
    if (!from || !to) continue;
    const path = routeBetween(
      from,
      to,
      [...boxes]
        .filter(([id]) => id !== edge.from && id !== edge.to)
        .map(([, box]) => box),
    );
    if (!path.length) continue;
    const [stroke, line, dash] = routes[kind];
    ctx.beginPath();
    ctx.strokeStyle = stroke;
    ctx.lineWidth = line;
    ctx.setLineDash(dash);
    ctx.moveTo(...path[0]);
    for (let i = 1; i < path.length - 1; i++) {
      const [x, y] = path[i];
      const back = path[i - 1],
        next = path[i + 1];
      const round = (point: Point): Point => {
        const fraction = Math.min(
          0.06,
          4 / Math.hypot(point[0] - x, point[1] - y),
        );
        return [x + (point[0] - x) * fraction, y + (point[1] - y) * fraction];
      };
      const begin = round(back),
        end = round(next);
      ctx.lineTo(...begin);
      ctx.quadraticCurveTo(x, y, ...end);
    }
    ctx.lineTo(...path[path.length - 1]);
    ctx.stroke();
    ctx.setLineDash([]);
  }
}

function linkKind(edge: Link, layout: Landscape) {
  return edge.kind === "backbone"
    ? edge.kind
    : (layout.special[[edge.from, edge.to].sort().join("-")] ?? edge.kind);
}
