import {
  button,
  element as h,
  field,
  panel,
  select,
  titleCase,
} from "./ui.mjs";
import { landscapes } from "./positions.mjs";

const simple = new Set([
  "end",
  "pass",
  "draw",
  "setup-gnu",
  "scan",
  "steal",
  "retry-attack",
]);
const labels = {
  end: "Finish phase",
  march: "March",
  move: "Move",
  build: "Build",
  compile: "Compile",
  "roll-out": "Roll Out",
  job: "Run IBM job",
  keep: "Keep three",
  "setup-microsoft": "Place Microsoft",
  "setup-ibm": "Place IBM",
  "setup-virus": "Place Virus",
  "setup-worm": "Place Worm",
};
const choice = (values) => values.map((value) => [value, String(value)]);
const split = (value) => value.trim().split(/\s+/).filter(Boolean);

function parsedActions(view) {
  const actions = new Map();
  for (const fragment of view.commands.split(/\n|\s+\|\s+/)) {
    const [command] = split(fragment);
    if (
      command &&
      /^[a-z][a-z-]*$/.test(command) &&
      !["draft", "interrupt", "discard-pile"].includes(command)
    ) {
      const existing = actions.get(command) ?? [];
      actions.set(command, [...existing, fragment.trim()]);
    }
  }
  return actions;
}

function actionFields(command, view, selected) {
  if (simple.has(command)) return [];
  const nodes = choice(view.nodes.map((node) => node.id));
  const cards = view.hand.map((card) => [
    String(card.id),
    `${card.name} · ${card.suit} · ${card.id}`,
  ]);
  const node = (name, label, initial = selected) =>
    field(label, select(name, nodes, initial));
  const card = (name, label = "Card") =>
    field(label, select(name, cards, cards[0]?.[0]));
  const text = (name, label, placeholder) =>
    field(label, h("input", { name, placeholder, maxlength: 140 }));
  if (command === "move" || command === "march") {
    const routes = view.moves ?? [];
    const origins = [...new Set(routes.map((route) => route.from))];
    const from = select("from", choice(origins), selected);
    const to = select("to", []);
    const count = h("input", {
      name: "count",
      type: "number",
      min: 1,
      value: 1,
      required: true,
    });
    const guide = h("p");
    const updateCount = () => {
      const route = routes.find(
        (route) => route.from === from.value && route.to === to.value,
      );
      count.max = route?.max ?? 0;
      if (route && Number(count.value) > route.max) count.value = route.max;
      guide.textContent = route
        ? `Move up to ${route.max} processes · ${from.value} → ${to.value}`
        : "No normal movement route is available.";
    };
    const updateRoute = () => {
      to.replaceChildren(
        ...routes
          .filter((route) => route.from === from.value)
          .map((route) => h("option", { value: route.to }, route.to)),
      );
      updateCount();
    };
    from.addEventListener("change", updateRoute);
    to.addEventListener("change", updateCount);
    updateRoute();
    return [
      field("Origin", from),
      field("Destination", to),
      field("Processes", count),
      guide,
      command === "march"
        ? text("follow", "Optional second move", "FROM TO COUNT")
        : null,
    ];
  }
  if (command === "battle") {
    const targets = view.targets ?? [];
    const site = select(
      "site",
      choice([...new Set(targets.map((target) => target.node))]),
      selected,
    );
    const defender = select("seat", []);
    const updateTargets = () => {
      defender.replaceChildren(
        ...targets
          .filter((target) => target.node === site.value)
          .map((target) => {
            const player = view.players[target.defender - 1];
            return h(
              "option",
              { value: player.seat },
              `Seat ${player.seat} · ${player.faction}`,
            );
          }),
      );
    };
    site.addEventListener("change", updateTargets);
    updateTargets();
    return [field("Battle site", site), field("Defender", defender)];
  }
  const corners = choice((view.placement ?? []).map((site) => site.node));
  if (command === "setup-microsoft") {
    const hq = select("hq", corners, selected);
    const services = ["license", "build", "update"].map((type) =>
      select(type, []),
    );
    const updateSites = () => {
      const placement = view.placement.find((site) => site.node === hq.value);
      const sites = new Set([hq.value]);
      for (const link of view.links.filter((link) => link.kind === "open")) {
        if (link.from === hq.value) sites.add(link.to);
        else if (link.to === hq.value) sites.add(link.from);
      }
      services.forEach((control, index) =>
        control.replaceChildren(
          ...[...sites].map((site) =>
            h(
              "option",
              { value: site, selected: placement?.services[index] === site },
              site,
            ),
          ),
        ),
      );
    };
    hq.addEventListener("change", updateSites);
    updateSites();
    return [
      field("Headquarters", hq),
      field("License Server", services[0]),
      field("Build Server", services[1]),
      field("Windows Update", services[2]),
    ];
  }
  if (command === "setup-ibm")
    return [
      field("Mainframe corner", select("corner", corners, selected)),
      field(
        "Operator",
        select(
          "operator",
          choice(["compiler", "provisioning", "strike", "salvage"]),
        ),
      ),
    ];
  if (command === "setup-virus")
    return [
      field("Host corner", select("corner", corners, selected)),
      field(
        "Target suit",
        select("suit", choice(["Compute", "Storage", "Network"])),
      ),
    ];
  if (command === "setup-worm")
    return [
      field(
        "Profile",
        select("profile", choice(["thief", "recycler", "ranger"])),
      ),
      field(
        "Off-grid region",
        select("region", choice(view.regions.map((region) => region.id))),
      ),
    ];
  if (command === "keep")
    return [1, 2, 3].map((i) => card(`card${i}`, `Card ${i}`));
  if (command === "build")
    return [
      field(
        "Service",
        select("service", choice(["license", "server", "update"])),
      ),
      node("site", "Build site"),
      text("payments", "Connected License payment sites", "A2 A3"),
    ];
  if (command === "compile") {
    const selection = select("card", cards);
    const cost = h("p");
    const updateCost = () => {
      const card = view.hand.find(
        (item) => String(item.id) === selection.value,
      );
      cost.textContent =
        card?.cost === undefined
          ? "See faction and effect details for compilation requirements."
          : `Cost · ${card.cost} ${card.costSuit} · Reward ${card.points} points`;
    };
    selection.addEventListener("change", updateCost);
    updateCost();
    return [
      field("Card", selection),
      cost,
      text("sites", "Service sites and any effect choice", "NODE …"),
    ];
  }
  if (
    command === "place-landmark" ||
    command === "recruit" ||
    command === "organize"
  )
    return [node("site", "Site")];
  if (command === "open-link") {
    const routes = view.links.filter((link) => link.kind === "closed");
    const from = select(
      "from",
      choice([...new Set(routes.map((link) => link.from))]),
      selected,
    );
    const to = select("to", []);
    const updateRoutes = () =>
      to.replaceChildren(
        ...routes
          .filter((link) => link.from === from.value)
          .map((link) => h("option", { value: link.to }, link.to)),
      );
    from.addEventListener("change", updateRoutes);
    updateRoutes();
    return [
      field("From", from),
      field("To", to),
      card("payment", "Card payment"),
    ];
  }
  if (command === "submit")
    return [
      card("card"),
      field(
        "Job column",
        select("column", choice(["recruit", "move", "battle", "build"])),
      ),
    ];
  if (command === "job")
    return [
      field(
        "Queue index",
        h("input", {
          name: "index",
          type: "number",
          min: 1,
          value: 1,
          required: true,
        }),
      ),
      text(
        "targets",
        "Job destination or movement choices",
        "NODE or FROM TO COUNT",
      ),
    ];
  if (command === "issue")
    return [card("card", "Matching card"), node("site", "License site")];
  if (command === "roll-out" || command === "licenses")
    return [text("sites", "Sites in order", "A1 A2")];
  if (
    command === "discard" ||
    command === "commit" ||
    command === "train" ||
    command === "admin" ||
    command === "gift"
  )
    return [card("card")];
  return [text("arguments", "Action choices", "Enter the choices shown above")];
}

function outcome(view) {
  const victor = view.players.find((player) => player.seat === view.winner);
  const ally = view.players.find((player) => player.seat === view.coalition);
  return panel(
    "Match complete",
    h("h3", {}, `${victor.faction} wins · ${view.victory}`),
    view.winningCard ? h("p", {}, view.winningCard) : null,
    ally ? h("p", {}, `${ally.faction} shares the victory.`) : null,
    h("a", { href: "#match-log" }, "Review your log"),
    " · ",
    h("a", { href: "/" }, "Return home"),
  );
}

export function createMatchScreen(root, submit) {
  let view;
  let selected;
  let list = false;
  let overlay = "pieces";
  let boardResize;
  let draft;
  let sending = false;
  let promptKey;
  const main = h("div");
  const dialog = h("dialog", { "aria-labelledby": "action-title" });
  dialog.addEventListener("close", () => {
    draft = null;
    const action = main.querySelector("[data-open-action]");
    if (document.activeElement === document.body && action) action.focus();
  });
  const announcements = h("p", { role: "status", "aria-live": "polite" });
  root.replaceChildren(announcements, main, dialog);

  async function play(command, args = [], retry) {
    if (sending) return;
    sending = true;
    const action = retry?.id
      ? retry
      : { id: crypto.randomUUID(), revision: view.revision };
    const accepted = await submit(command, args, action.id, action.revision);
    sending = false;
    return accepted;
  }

  function open(command, syntax, prior = null) {
    draft ??= { command };
    const problem = h("p", { role: "status" });
    const form = h("form", {
      class: "action-form",
      async onsubmit(event) {
        event.preventDefault();
        const fields = new FormData(event.currentTarget);
        const originalRevision = view.revision;
        const args = [...fields.values()].flatMap(split);
        const key = args.join(" ");
        if (command === "keep" && new Set(args).size !== 3) {
          problem.textContent = "Choose three different cards.";
          return;
        }
        if (draft.key !== key || draft.revision !== view.revision) {
          Object.assign(draft, {
            key,
            revision: view.revision,
            id: crypto.randomUUID(),
          });
        }
        submitButton.disabled = true;
        problem.textContent = "Sending…";
        const accepted = await play(command, args, draft);
        submitButton.disabled = false;
        if (accepted) dialog.close();
        else if (
          view.revision !== originalRevision &&
          parsedActions(view).has(command)
        ) {
          open(command, parsedActions(view).get(command), fields);
        } else {
          problem.textContent =
            "Check the match status and update your choices.";
        }
      },
    });
    const submitButton = h("button", { class: "primary" }, "Submit");
    form.append(
      ...actionFields(command, view, selected).filter(Boolean),
      problem,
      h(
        "div",
        {},
        submitButton,
        button("Cancel", () => dialog.close()),
      ),
    );
    if (prior) {
      for (const [name, value] of prior) {
        const control = form.elements.namedItem(name);
        if (
          control &&
          (control.tagName !== "SELECT" ||
            [...control.options].some((option) => option.value === value))
        ) {
          control.value = value;
          control.dispatchEvent(new Event("change"));
        }
      }
      problem.textContent =
        "Board updated. Review your choices before submitting.";
    }
    dialog.replaceChildren(
      h("h2", { id: "action-title" }, labels[command] ?? titleCase(command)),
      h("p", {}, syntax.join(" · ")),
      form,
    );
    if (!dialog.open) dialog.showModal();
  }

  function actionsPanel(actions) {
    const prompt = view.battle
      ? `Battle at ${view.battle.node} · ${view.battle.window} · Seat ${view.battle.responder} responds`
      : view.commands.startsWith("Waiting")
        ? view.commands
        : view.phase
          ? `${view.phase} · Available actions`
          : "Setup";
    const controls = [];
    if (view.draft && view.commands.startsWith("draft ")) {
      for (const card of view.draft) {
        controls.push(
          button(
            card.profile ? `${card.faction} · ${card.profile}` : card.faction,
            () => play("draft", [card.faction.toLowerCase()]),
            {
              disabled: card.locked,
              title: card.locked ? "Draft card locked" : null,
            },
          ),
        );
      }
    }
    if (view.battle?.responder === view.seat) {
      const options = view.interrupts ?? [];
      for (const card of options)
        controls.push(
          button(`Play ${card.name}`, () =>
            play("interrupt", [String(card.id)]),
          ),
        );
      if (!options.length)
        controls.push(
          h(
            "p",
            {},
            "No matching Interrupt in your hand. Choose Pass or an available effect.",
          ),
        );
    }
    if (
      !view.winner &&
      view.phase === "Run" &&
      view.active === view.seat &&
      actions.has("end") &&
      view.hand.length &&
      view.links.some((link) => link.kind === "closed")
    ) {
      controls.push(
        button("Open link", () =>
          open("open-link", ["Pick a closed link and pay a card."]),
        ),
      );
    }
    for (const [command, syntax] of actions) {
      controls.push(
        button(
          labels[command] ?? titleCase(command),
          () => {
            if (
              command === "end" &&
              view.phase === "Run" &&
              view.actionsSpent < view.actionLimit
            ) {
              open("end", [
                `Continue to Sync with ${view.actionLimit - view.actionsSpent} unused actions?`,
              ]);
            } else if (simple.has(command)) {
              play(command);
            } else {
              open(command, syntax);
            }
          },
          { "data-open-action": command },
        ),
      );
    }
    if (controls.length && !view.winner) {
      controls.push(
        h(
          "details",
          {},
          h("summary", {}, "Compound action"),
          h(
            "form",
            {
              onsubmit(event) {
                event.preventDefault();
                const [command, ...args] = split(
                  new FormData(event.currentTarget).get("action"),
                );
                if (command) play(command, args);
              },
            },
            field(
              "Typed action",
              h("input", {
                name: "action",
                placeholder: "target, abstract, sudo, or another action",
                required: true,
              }),
            ),
            h("button", {}, "Submit action"),
            h("pre", {}, view.commands),
          ),
        ),
      );
    }
    return panel(
      prompt,
      h("div", { class: "actions", id: "actions" }, controls),
    );
  }

  function board(actions) {
    boardResize?.disconnect();
    const layout = landscapes[view.map.toLowerCase()];
    const coords = layout.points;
    const linkKind = (link) =>
      layout.special[[link.from, link.to].sort().join("-")] ?? link.kind;
    const graph = h("div", { class: "graph", "aria-label": "Board map" });
    const links = h("div", { "aria-hidden": "true" });
    const point = (id) => coords[id] ?? [50, 50];
    const drawLinks = () => {
      const { width, height } = graph.getBoundingClientRect();
      if (!width || !height) return;
      links.replaceChildren(
        ...view.links.map((edge) => {
          const [x1, y1] = point(edge.from);
          const [x2, y2] = point(edge.to);
          const dx = ((x2 - x1) * width) / 100;
          const dy = ((y2 - y1) * height) / 100;
          return h("span", {
            class: `edge ${linkKind(edge)}`,
            style: `left:${x1}%;top:${y1}%;width:${Math.hypot(dx, dy)}px;transform:rotate(${Math.atan2(dy, dx)}rad)`,
          });
        }),
      );
    };
    if (view.map.toLowerCase() === "outage") {
      const active = new Set(view.nodes.map((node) => node.id));
      for (const id of Object.keys(coords).filter((id) => !active.has(id))) {
        const [x, y] = point(id);
        graph.append(
          h(
            "span",
            { class: "region-label outage", style: `left:${x}%;top:${y}%` },
            `${id} covered`,
          ),
        );
      }
    }
    {
      for (const [name, boundary] of layout.regions) {
        const vertices = boundary.map((id) => point(id));
        const polygon = vertices.map(([x, y]) => `${x}% ${y}%`).join(", ");
        const x =
          vertices.reduce((sum, [value]) => sum + value, 0) / vertices.length;
        const y =
          vertices.reduce((sum, [, value]) => sum + value, 0) / vertices.length;
        graph.append(
          h("span", {
            class: "region-fill",
            "aria-hidden": "true",
            style: `clip-path:polygon(${polygon})`,
          }),
          h(
            "span",
            {
              class: "region-label",
              "aria-hidden": "true",
              style: `left:${x}%;top:${y}%`,
            },
            name,
          ),
        );
      }
    }
    graph.append(links);
    const nodeList = h("div", {
      class: "nodes",
      "aria-label": "Board node list",
    });
    function nodeButton(node, graphNode) {
      const [x, y] = point(node.id);
      const control = button(
        node.id,
        () => {
          selected = node.id;
          render();
          main.querySelector(`[data-node="${node.id}"]`)?.focus();
        },
        {
          "data-node": node.id,
          "aria-pressed": selected === node.id,
          "aria-label": `${node.id} ${node.suit}, ${node.ruler ? "ruled by seat " + node.ruler : "unruled"}`,
          style: graphNode ? `left:${x}%;top:${y}%` : null,
        },
      );
      control.append(
        h(
          "small",
          {},
          overlay === "control"
            ? node.ruler
              ? `Seat ${node.ruler}`
              : "Unruled"
            : `${node.suit[0]} · ${node.processes.join("/")}`,
        ),
      );
      return control;
    }
    for (const node of view.nodes) {
      graph.append(nodeButton(node, true));
      nodeList.append(nodeButton(node, false));
    }
    if (!list) {
      boardResize = new ResizeObserver(drawLinks);
      boardResize.observe(graph);
    }
    const node = view.nodes.find((entry) => entry.id === selected);
    return panel(
      `Board · ${view.map}`,
      h(
        "div",
        { class: "board-tools" },
        button(
          list ? "Show map" : "Show node list",
          (event) => {
            list = !list;
            render();
            main.querySelector("#board-mode")?.focus();
          },
          { id: "board-mode" },
        ),
        button(
          overlay === "control" ? "Show pieces" : "Show control",
          () => {
            overlay = overlay === "control" ? "pieces" : "control";
            render();
            main.querySelector("#board-overlay")?.focus();
          },
          { id: "board-overlay" },
        ),
      ),
      list ? nodeList : graph,
      node
        ? h(
            "section",
            { class: "inspector" },
            h("h3", {}, `${node.id} · ${node.suit}`),
            h(
              "p",
              {},
              `${node.ruler ? "Ruled by seat " + node.ruler : "Unruled"} · Processes ${node.processes.join("/")}`,
            ),
            h(
              "p",
              {},
              `Slots · ${node.slots.map((slot) => (slot ? slot.name + (slot.owner ? ` (seat ${slot.owner})` : "") : "empty")).join(", ") || "none"}`,
            ),
            node.landmarks.length
              ? h("p", {}, node.landmarks.join(", "))
              : null,
            h(
              "p",
              {},
              "Routes · " +
                view.links
                  .filter(
                    (link) => link.from === node.id || link.to === node.id,
                  )
                  .map(
                    (link) =>
                      `${link.from === node.id ? link.to : link.from} (${linkKind(link)})`,
                  )
                  .join(", "),
            ),
            h(
              "div",
              { class: "actions" },
              ["move", "march", "battle", "build", "place-landmark", "recruit"]
                .filter((command) => actions.has(command))
                .map((command) =>
                  button(labels[command] ?? titleCase(command), () =>
                    open(command, actions.get(command)),
                  ),
                ),
            ),
          )
        : null,
      h(
        "details",
        {},
        h("summary", {}, "Off-grid regions"),
        h(
          "ul",
          {},
          view.regions.map((region) =>
            h("li", {}, `${region.id} · ${region.adjacent.join(", ")}`),
          ),
        ),
      ),
    );
  }

  function render() {
    const actions = parsedActions(view);
    main.dataset.revision = view.revision;
    const log = h(
      "details",
      { id: "match-log", open: main.querySelector("#match-log")?.open ?? true },
      h("summary", {}, "Your log"),
      h("pre", {}, view.log || "No events yet."),
    );
    const details = h(
      "details",
      { open: main.querySelector("#faction")?.open, id: "faction" },
      h("summary", {}, "Faction and public standing"),
      h("pre", {}, view.details),
    );
    main.replaceChildren(
      panel(
        `Seat ${view.seat} · ${view.players[view.seat - 1].faction}`,
        h(
          "p",
          {},
          `Seat ${view.active} · ${view.phase ?? "Setup"} · Deck ${view.deckCount}`,
        ),
        h(
          "ul",
          { class: "scores" },
          view.players.map((player) =>
            h(
              "li",
              {},
              `${player.seat} ${player.faction} · ${player.scoreRemoved ? "Score removed" : player.score + " points"} · Hand ${player.handCount}`,
            ),
          ),
        ),
      ),
      view.winner ? outcome(view) : null,
      h(
        "div",
        { class: "workspace" },
        h(
          "div",
          {},
          board(actions),
          panel(
            "Your hand",
            view.hand.length
              ? h(
                  "ul",
                  { class: "cards" },
                  view.hand.map((card) =>
                    h("li", {}, `${card.name} · ${card.suit} · #${card.id}`),
                  ),
                )
              : h("p", {}, "Your hand is empty."),
          ),
        ),
        h(
          "aside",
          {},
          actionsPanel(actions),
          panel(
            "Match details",
            details,
            log,
            h(
              "details",
              {},
              h("summary", {}, "Market"),
              h("pre", {}, view.market),
            ),
          ),
        ),
      ),
    );
  }

  return {
    update(next) {
      if (next.revision === view?.revision) return;
      view = next;
      selected ??= view.battle?.node ?? view.nodes[0].id;
      const key = view.battle
        ? `${view.battle.node}/${view.battle.window}/${view.battle.responder}`
        : view.commands.split("\n")[0];
      if (key !== promptKey) {
        announcements.textContent = view.winner
          ? `Match complete. Seat ${view.winner} wins.`
          : view.battle
            ? `${view.battle.window} at ${view.battle.node}. Seat ${view.battle.responder} responds.`
            : view.commands.startsWith("Waiting")
              ? key
              : `Seat ${view.active} · ${view.phase ?? "Setup"}. Choices updated.`;
        promptKey = key;
      }
      const target = document.activeElement?.getAttribute("data-open-action");
      render();
      if (target && !dialog.open)
        main.querySelector(`[data-open-action="${target}"]`)?.focus();
    },
  };
}
