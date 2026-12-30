import { landscapes } from "./positions.mjs";
import { factionForTerm, factionPattern } from "./assets/phrases.mjs";
import { factionTone } from "./assets/icons.mjs";
import { routeBetween } from "./routes.mjs";
import { element as h } from "./ui.mjs";

export function regionPosition(layout, id, boundary) {
  // Campus F1's centroid lands inside the B1 clearing control.
  if (layout === landscapes.campus && id === "F1") return [34, 17];
  const points = boundary.map((site) => layout.points[site]).filter(Boolean);
  return points.length
    ? [0, 1].map(
        (axis) => points.reduce((sum, point) => sum + point[axis], 0) / points.length,
      )
    : [50, 50];
}

const matchTerms = new RegExp(factionPattern.source + "|\\b(?:Init|Run|Sync)\\b", "gi");

export function matchTextParts(text, players) {
  const parts = [];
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

export function decorateMatchText(root, players) {
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  const entries = [];
  while (walker.nextNode()) {
    const node = walker.currentNode;
    if (node.parentElement.closest("option, .faction-text, .phase-keyword, [data-react-pane]"))
      continue;
    const parts = matchTextParts(node.data, players);
    if (parts.length > 1) entries.push([node, parts]);
  }
  for (const [node, parts] of entries)
    node.replaceWith(...parts.map((part) => typeof part === "string"
      ? part : h(part.tag, { class: part.className }, part.value)));
}

export function drawBoard(canvas, view, layout) {
  const { width, height } = canvas.getBoundingClientRect();
  if (!width || !height) return;
  const scale = window.devicePixelRatio || 1;
  canvas.width = width * scale;
  canvas.height = height * scale;
  const ctx = canvas.getContext("2d");
  const palette = getComputedStyle(canvas);
  const color = (name) => palette.getPropertyValue("--board-" + name).trim();
  const routes = {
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
  const point = (id) => [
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
  for (const control of canvas.parentElement.querySelectorAll(".clearing")) {
    control.parentElement.style.setProperty(
      "--edge-x",
      control.offsetWidth / 2 + 10 + "px",
    );
    control.parentElement.style.setProperty(
      "--edge-y",
      control.offsetHeight / 2 + 10 + "px",
    );
  }
  const boxes = new Map(
    [...canvas.parentElement.querySelectorAll(".clearing[data-node]")].map(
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
      const round = (point) => {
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
    ctx.lineTo(...path.at(-1));
    ctx.stroke();
    ctx.setLineDash([]);
  }
}

function linkKind(edge, layout) {
  return edge.kind === "backbone"
    ? edge.kind
    : (layout.special[[edge.from, edge.to].sort().join("-")] ?? edge.kind);
}
