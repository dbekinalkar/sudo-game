import { info } from "./turn.mjs";
import { routeBetween } from "./routes.mjs";
import { button, element as h } from "./ui.mjs";
import { landscapes } from "./positions.mjs";
import { rules, suitBadge, suitClass, suitIcons } from "./rules.mjs";

import {
  factionClass,
  factionTone,
  factionIcon,
  serviceIcon,
  tokenIcon,
} from "./assets/icons.mjs";

const factionTerms = {
  Microsoft: [
    "Microsoft",
    "Microsoft HQ",
    "Deployment Server",
    "License Generator",
    "Build Server",
    "System Restore",
    "Run as Administrator",
  ],
  IBM: [
    "IBM",
    "Mainframe",
    "Mainframes",
    "System ABEND",
    "Cold Start",
    "System Operator",
    "System Operators",
    "System Job",
    "System Jobs",
  ],
  GNU: [
    "GNU",
    "Copyleft",
    "Clean Install",
    "Distribution",
    "Distributions",
    "Maintainer",
    "Maintainers",
    "Repo",
  ],
  Worm: ["Worm", "Worm pawn"],
  "Worm 2": ["Worm 2"],
  Virus: ["Virus", "Infected Host", "Infected Hosts"],
  AWS: ["AWS", "Gateway", "Data Center", "Billing Center"],
  "AT&T": ["AT&T", "Exchange"],
  Botnet: ["Botnet", "Payload", "DDoS", "Lockout", "Blackmail", "Phishing"],
  "AI Swarm": ["AI Swarm", "Orchestrator", "Overload"],
  "Scale AI": ["Scale AI", "Labeling Center"],
  SpaceX: ["SpaceX", "StarLink", "StarShield", "Constellation"],
  CrowdStrike: ["CrowdStrike", "Detection Endpoint", "Prevention Endpoint"],
  "Dancing Bears": ["Dancing Bears", "Persistence"],
};
const factionForTerm = new Map(
  Object.entries(factionTerms).flatMap(([faction, terms]) =>
    terms.map((term) => [term.toLowerCase(), factionTone(faction)]),
  ),
);
const factionPattern = new RegExp(
  "\\b(?:" +
    [...factionForTerm.keys()].sort((a, b) => b.length - a.length).join("|") +
    "|seat [1-4])\\b",
  "gi",
);

export function decorateMatchText(root, players) {
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  const terms = new RegExp(
    factionPattern.source + "|\\b(?:Init|Run|Sync)\\b",
    "gi",
  );
  const entries = [];
  while (walker.nextNode()) {
    const node = walker.currentNode;
    if (node.parentElement.closest("option, .faction-text, .phase-keyword"))
      continue;
    const matches = [...node.data.matchAll(terms)];
    if (matches.length) entries.push([node, matches]);
  }
  for (const [node, matches] of entries) {
    const parts = [];
    let offset = 0;
    for (const match of matches) {
      const word = match[0].toLowerCase();
      if (["Init", "Run", "Sync"].includes(match[0])) {
        parts.push(
          node.data.slice(offset, match.index),
          h("strong", { class: "phase-keyword phase-" + word }, match[0]),
        );
        offset = match.index + match[0].length;
        continue;
      }
      const seatFaction = players[Number(word.at(-1)) - 1]?.faction;
      const faction =
        factionForTerm.get(word) ??
        (seatFaction ? factionTone(seatFaction) : null);
      if (!faction || faction === "unassigned") continue;
      parts.push(
        node.data.slice(offset, match.index),
        h("span", { class: "faction-text faction-" + faction }, match[0]),
      );
      offset = match.index + match[0].length;
    }
    if (parts.length) node.replaceWith(...parts, node.data.slice(offset));
  }
}

function draw(canvas, view, layout) {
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
    const points = boundary.map(point);
    const average = (axis) =>
      points.reduce((sum, xy) => sum + xy[axis], 0) / points.length;
    ctx.fillStyle = regionLabel;
    ctx.font = "11px monospace";
    ctx.fillText(id, average(0), average(1));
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

function clearingTokens(node) {
  const tokens = [
    { name: "License token", faction: "Microsoft", count: node.licenses },
    { name: "Adoption token", faction: "GNU", count: Number(node.adopted) },
    { name: "Bricked clearing", faction: "Worm", count: Number(node.bricked) },
  ].filter(({ count }) => count);
  for (const { name, faction } of node.tokens ?? []) {
    const existing = tokens.find(
      (token) => token.name === name && token.faction === faction,
    );
    if (existing) ++existing.count;
    else tokens.push({ name, faction, count: 1 });
  }
  return tokens;
}

const tokenLabel = ({ count, name }) =>
  count === 1 ? "1 " + name : count + " " + name + "s";

function tokenMark(token) {
  return h(
    "span",
    {
      class: "token-mark faction-" + factionTone(token.faction),
      title: tokenLabel(token),
    },
    tokenIcon(token.name, token.faction),
    token.count > 1 ? h("b", {}, token.count) : null,
  );
}

function clearing(view, node, selected, option, state, pending, pick, coords) {
  const capture = view.response?.node === node.id;
  const legal = Boolean(option);
  const tokens = clearingTokens(node);
  const occupiedSlots = node.slots.filter(Boolean);
  const description = [
    node.id + " " + node.suit,
    node.ruler ? "ruled by seat " + node.ruler : "unruled",
    legal
      ? "legal target"
      : state === "unavailable"
        ? "unavailable as a target"
        : null,
    `${occupiedSlots.length} of ${node.slots.length} expansion slots occupied`,
    ...occupiedSlots.map(({ name }) => name),
    tokens.length
      ? "Tokens include " + tokens.map(tokenLabel).join(", ")
      : null,
  ]
    .filter(Boolean)
    .join(", ");
  const pieces = node.processes.flatMap((count, index) =>
    count
      ? [
          h(
            "span",
            {
              class: "piece-mark " + factionClass(view.players[index]),
              title: `${view.players[index].faction} · ${count} processes`,
            },
            factionIcon(index + 1, view.players[index].faction),
            h("b", {}, count),
          ),
        ]
      : [],
  );
  const expansionSlots = node.slots.map((slot, index) =>
    h(
      "span",
      {
        class: slot
          ? "expansion-slot occupied-slot " +
            (slot.owner ? factionClass(view.players[slot.owner - 1]) : "")
          : "expansion-slot",
        title: `Expansion slot ${index + 1} · ${slot?.name ?? "Open"}`,
      },
      slot ? serviceIcon(slot.name) : null,
    ),
  );
  for (const player of view.players.filter((player) => player.pawn === node.id))
    pieces.push(
      h(
        "span",
        {
          class: "piece-mark " + factionClass(player),
          title: player.faction + " · " + player.profile,
        },
        factionIcon(player.seat, player.faction),
      ),
    );
  const control = h(
    "button",
    {
      type: "button",
      class: `clearing ${suitClass(node.suit)}${capture ? " response-site" : ""}${legal ? " legal-site" : ""}`,
      "data-node": node.id,
      "data-next-option": pending ? null : option?.value,
      "data-choice-state": state,
      "data-choice-available": state === "selected" && legal,
      "aria-pressed": String(selected === node.id || state === "selected"),
      "aria-label": description,
      onclick: () => pick(node.id),
    },
    h(
      "span",
      { class: "clearing-head" },
      h("strong", {}, node.id),
      h(
        "span",
        { class: "clearing-suit", title: node.suit },
        suitIcons[node.suit] ?? "◇",
      ),
    ),
    h("span", { class: "piece-row" }, pieces),
    h(
      "small",
      {},
      node.ruler
        ? h(
            "span",
            {
              class: factionClass(view.players[node.ruler - 1]),
              title: "Ruler",
            },
            factionIcon(node.ruler, view.players[node.ruler - 1].faction),
          )
        : null,
      h("span", { class: "expansion-slots" }, expansionSlots),
      node.landmarks.length
        ? h("span", { title: node.landmarks.join(", ") }, " · ✦")
        : null,
    ),
    tokens.length
      ? h("span", { class: "token-row" }, tokens.map(tokenMark))
      : null,
  );
  return h(
    "div",
    {
      class: "clearing-cell",
      style: coords ? `--x:${coords[0]}%;--y:${coords[1]}%` : null,
    },
    control,
    info(`Clearing ${node.id}`, () => {
      const inspector = clearingInspector(view, node);
      decorateMatchText(inspector, view.players);
      return inspector;
    }),
  );
}

export function mapPanel(view, selected, options, mode, callbacks) {
  const layout = landscapes[view.map.toLowerCase()];
  const isList = mode === "list";
  const canvas = h("canvas", { "aria-hidden": "true" });
  const graph = h("div", {
    class: isList ? "clearing-list" : "network-map",
    "aria-label": "Board clearings",
  });
  if (!isList) graph.routeLinks = view.links;
  graph.addEventListener("click", (event) => {
    if (
      !event.target.closest(
        "button, .term-popover, .clearing-cell, .map-target-prompt",
      )
    )
      callbacks.deselect();
  });
  const legal = new Map(
    options.filter((item) => item.site).map((item) => [item.site, item]),
  );
  const anchored = options.filter((item) => item.anchor);
  const anchor = anchored[0]?.anchor;
  const choiceState = (id) => {
    if (
      callbacks.selectedSites?.has(id) ||
      (!callbacks.selectedSites && id === selected)
    )
      return "selected";
    if (legal.has(id)) return "selectable";
    if (callbacks.offeredSites?.has(id)) return "unavailable";
    return null;
  };
  const coordinates = { ...layout.points };
  if (!isList) {
    graph.append(canvas);
    if (view.map.toLowerCase() === "outage") {
      const playable = new Set(view.nodes.map((site) => site.id));
      for (const [id, [x, y]] of Object.entries(layout.points)) {
        if (!playable.has(id))
          graph.append(
            h(
              "span",
              { class: "covered-site", style: `left:${x}%;top:${y}%` },
              `${id} covered`,
            ),
          );
      }
    }
    callbacks.observe(graph, () => draw(canvas, view, layout));
  }
  for (const site of view.nodes)
    graph.append(
      clearing(
        view,
        site,
        selected,
        legal.get(site.id),
        choiceState(site.id),
        callbacks.choicePending,
        callbacks.pick,
        isList ? null : layout.points[site.id],
      ),
    );
  for (const region of view.regions.filter(
    ({ id }) =>
      id === selected ||
      choiceState(id) ||
      view.players.some(({ pawn }) => pawn === id),
  )) {
    const option = legal.get(region.id);
    const boundary =
      layout.regions.find(([id]) => id === region.id)?.[1] ?? region.adjacent;
    const nearby = boundary.map((id) => layout.points[id]).filter(Boolean);
    const coords = nearby.length
      ? [0, 1].map(
          (axis) =>
            nearby.reduce((sum, point) => sum + point[axis], 0) / nearby.length,
        )
      : [50, 50];
    coordinates[region.id] = coords;
    const occupants = view.players.filter(({ pawn }) => pawn === region.id);
    graph.append(
      button(
        [
          region.id,
          ...occupants.map((player) =>
            h(
              "span",
              {
                class: factionClass(player),
                title: player.faction + " · " + player.profile,
              },
              factionIcon(player.seat, player.faction),
            ),
          ),
        ],
        () => callbacks.pick(region.id),
        {
          class: "region-target" + (option ? " legal-site" : ""),
          "aria-label": `Off-grid region ${region.id}${occupants.map((player) => ", " + player.faction + " " + player.profile).join("")}${option ? ", legal target" : ""}`,
          "aria-pressed": String(
            region.id === selected || choiceState(region.id) === "selected",
          ),
          "data-node": region.id,
          "data-next-option": callbacks.choicePending ? null : option?.value,
          "data-choice-state": choiceState(region.id),
          "data-choice-available":
            choiceState(region.id) === "selected" && Boolean(option),
          style: isList ? null : `--x:${coords[0]}%;--y:${coords[1]}%`,
        },
      ),
    );
  }
  if (anchor && coordinates[anchor]) {
    const [x, y] = coordinates[anchor];
    graph.append(
      h(
        "section",
        {
          class: "map-target-prompt",
          "aria-label": callbacks.choiceLabel + " at " + anchor,
          style: isList
            ? null
            : `--x:${x}%;--y:${y}%;--anchor-side:${x >= 50 ? -1 : 1}`,
        },
        h("strong", {}, `${callbacks.choiceLabel} · ${anchor}`),
        anchored.map((option) =>
          button(option.label, () => callbacks.choose(option.value), {
            "data-next-option": callbacks.choicePending ? null : option.value,
            "data-choice-state": "selectable",
            disabled: callbacks.choicePending,
          }),
        ),
      ),
    );
  }
  graph.addEventListener("keydown", (event) => {
    const directions = {
      ArrowLeft: [-1, 0],
      ArrowRight: [1, 0],
      ArrowUp: [0, -1],
      ArrowDown: [0, 1],
    };
    const direction = directions[event.key];
    const origin = coordinates[event.target.dataset.node];
    if (!direction || !origin) return;
    const next = [...graph.querySelectorAll("[data-node]")]
      .map(({ dataset: { node: id } }) => {
        const [x, y] = coordinates[id];
        const dx = x - origin[0],
          dy = y - origin[1];
        const forward = dx * direction[0] + dy * direction[1];
        const across = Math.abs(dx * direction[1] - dy * direction[0]);
        return { id, cost: forward > 0 ? forward + across * 2 : Infinity };
      })
      .sort((a, b) => a.cost - b.cost)[0];
    if (!Number.isFinite(next?.cost)) return;
    event.preventDefault();
    graph.querySelector(`[data-node="${next.id}"]`)?.focus();
  });
  return h(
    "section",
    { class: "board-surface", "aria-label": "Board · " + view.map },
    h(
      "header",
      { class: "board-tools" },
      h("strong", {}, view.map),
      h(
        "div",
        { class: "board-controls" },
        button(isList ? "Show map" : "Show node list", callbacks.toggleList, {
          id: "board-mode",
        }),
        info(
          "Map key",
          h(
            "div",
            {},
            h(
              "div",
              { class: "legend-suits" },
              ["Compute", "Storage", "Network", "Root", "Orbital"].map(
                suitBadge,
              ),
            ),
            h(
              "p",
              {},
              "Solid route · dashed closed · dotted backbone · teal bridge · banded barrier",
            ),
            h(
              "p",
              { class: "map-piece-key" },
              h("span", { class: "expansion-slot", "aria-hidden": "true" }),
              " Squares show expansion slots for buildings and hosts.",
            ),
            h(
              "p",
              { class: "map-piece-key" },
              h(
                "span",
                { class: "token-mark" },
                tokenIcon("Microsoft HQ token", "Microsoft"),
              ),
              " Rounded markers show tokens beside the expansion slots.",
            ),
            view.regions.length
              ? h(
                  "ul",
                  { class: "compact-list" },
                  view.regions.map((region) =>
                    h("li", {}, region.id + " · " + region.adjacent.join(", ")),
                  ),
                )
              : null,
          ),
        ),
      ),
    ),
    graph,
  );
}

function clearingInspector(view, node) {
  const tokens = clearingTokens(node);
  const layout = landscapes[view.map.toLowerCase()];
  return h(
    "div",
    { class: "clearing-inspector" },
    h(
      "p",
      { class: "inspector-selection " + suitClass(node.suit) },
      `Node suit · ${node.suit}`,
    ),
    h(
      "p",
      {},
      node.ruler
        ? `Ruled by ${view.players[node.ruler - 1].faction}`
        : "Unruled",
    ),
    h(
      "ul",
      { class: "compact-list" },
      node.processes.flatMap((count, index) =>
        count
          ? [
              h(
                "li",
                { class: factionClass(view.players[index]) },
                factionIcon(index + 1, view.players[index].faction),
                ` ${view.players[index].faction} · ${count} processes`,
              ),
            ]
          : [],
      ),
    ),
    ...view.players
      .filter((player) => player.pawn === node.id)
      .map((player) =>
        h(
          "p",
          { class: factionClass(player) },
          player.faction + " · " + player.profile,
        ),
      ),
    tokens.length ? h("h3", {}, "Tokens and markers") : null,
    tokens.length
      ? h(
          "ul",
          { class: "compact-list" },
          tokens.map((token) =>
            h(
              "li",
              { class: "faction-" + factionTone(token.faction) },
              tokenIcon(token.name, token.faction),
              " " + tokenLabel(token),
              token.name === "Microsoft HQ token"
                ? " · " + rules["Microsoft HQ"]
                : null,
            ),
          ),
        )
      : null,
    h("h3", {}, "Expansion slots"),
    h(
      "ul",
      { class: "compact-list" },
      node.slots.map((slot, index) =>
        h(
          "li",
          {},
          slot
            ? h(
                "details",
                {},
                h(
                  "summary",
                  {},
                  serviceIcon(slot.name),
                  " ",
                  `${index + 1} · ${slot.name}${slot.owner ? " · " + view.players[slot.owner - 1].faction : ""}${slot.activated ? " · Activated" : ""}`,
                ),
                h("p", {}, rules[slot.name] ?? "See the faction reference."),
              )
            : `${index + 1} · Open`,
        ),
      ),
    ),
    ...node.landmarks.map((name) =>
      h(
        "details",
        {},
        h("summary", {}, name),
        h("p", {}, rules[name] ?? "See the landmark reference."),
      ),
    ),
    h(
      "p",
      { class: "muted" },
      "Routes · " +
        view.links
          .filter((link) => link.from === node.id || link.to === node.id)
          .map(
            (link) =>
              `${link.from === node.id ? link.to : link.from} (${linkKind(link, layout)})`,
          )
          .join(", "),
    ),
  );
}
