import {
  button,
  element as h,
  field,
  panel,
  select,
  titleCase,
} from "./ui.mjs";
import { createMatchScreen } from "./match.mjs";

const app = document.getElementById("app");
const status = document.getElementById("status");
const identity = document.getElementById("identity");
const room = location.pathname.match(/^\/rooms\/([a-f0-9]{32})\/?$/)?.[1];
const base = room ? `/api/v1/rooms/${room}` : "/api/v1/rooms";
let lobby;
let match;
let busy = false;
let online = true;
let refreshing = false;

function message(text = "") {
  status.textContent = text;
}

async function request(path, body) {
  const options = {
    cache: "no-store",
    signal: AbortSignal.timeout(8000),
    ...(body === undefined
      ? {}
      : {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify(body),
        }),
  };
  const response = await fetch(base + path, options);
  const data = await response.json();
  if (!response.ok)
    throw Object.assign(new Error(data.error), { status: response.status });
  return { data, response };
}

function home() {
  const input = h("input", {
    required: true,
    name: "invite",
    placeholder: "Paste an invite link",
  });
  const open = h(
    "form",
    {
      onsubmit(event) {
        event.preventDefault();
        const id = input.value
          .trim()
          .match(/(?:^|\/rooms\/)([a-f0-9]{32})\/?$/)?.[1];
        if (id) location.assign(`/rooms/${id}`);
        else message("Enter a valid SUDO room link.");
      },
    },
    field("Room link", input),
    h("button", {}, "Join room"),
  );
  const resume = localStorage.getItem("sudo.lastRoom");
  app.replaceChildren(
    panel(
      "Play SUDO",
      button(
        "Create guest room",
        async () => {
          try {
            const { response } = await request("", {});
            location.assign(response.headers.get("Location"));
          } catch (error) {
            message(error.message);
          }
        },
        { class: "primary" },
      ),
      open,
      resume
        ? h("a", { href: `/rooms/${resume}` }, "Resume your previous room")
        : null,
      h("p", {}, h("a", { href: "/preview.html" }, "WASM setup check")),
    ),
  );
}

async function update(operation, body) {
  if (busy || !online) return;
  busy = true;
  message("");
  try {
    const { data } = await request(`/${operation}`, body);
    lobby = data;
    await refresh();
    if (!match) renderLobby();
  } catch (error) {
    message(error.message);
  } finally {
    busy = false;
  }
}

const roster = [
  ["microsoft", 10],
  ["ibm", 7],
  ["gnu", 3],
  ["virus", 2],
  ["worm", 5],
];
const pair = (value) => [value, titleCase(value)];
function configuration(config) {
  const players = select(
    "players",
    [2, 3, 4].map((value) => [value, `${value} players`]),
    config.players,
  );
  const map = select(
    "map",
    [
      "campus",
      "backbone",
      "switchboard",
      "firewall",
      "outage",
      "partition",
    ].map(pair),
    config.map,
  );
  const deck = select(
    "deck",
    ["base", "extensions", "automation"].map(pair),
    config.deck,
  );
  const setup = select(
    "setup",
    [
      ["standard", "Standard"],
      ["advanced", "Advanced fixed lineup"],
      ["draft", "Advanced draft"],
    ],
    config.setup,
  );
  const landmarks = select(
    "landmarks",
    [0, 1, 2].map((value) => [value, String(value)]),
    config.landmarks,
  );
  const overlayControls = [
    select(
      "brown",
      [
        ["0", "10"],
        ["1", "11"],
      ],
      String((config.overlays ?? 0) & 1),
    ),
    select(
      "darkGreen",
      [
        ["0", "6"],
        ["2", "8"],
      ],
      String((config.overlays ?? 0) & 2),
    ),
    select(
      "lightGreen",
      [
        ["0", "12"],
        ["4", "13"],
      ],
      String((config.overlays ?? 0) & 4),
    ),
  ];
  const overlays = h(
    "fieldset",
    {},
    h("legend", {}, "Outage overlays"),
    ...["Brown square", "Dark green circle", "Light green triangle"].map(
      (name, index) => field(name, overlayControls[index]),
    ),
  );
  const updateOverlays = () => {
    overlays.hidden = map.value !== "outage";
  };
  const factions = h("fieldset");
  const reach = h("p");
  const adjust = () => {
    const count = Number(players.value);
    for (const option of map.options)
      option.disabled = count > 2 && option.value !== "campus";
    if (count > 2) map.value = "campus";
    updateOverlays();
    setup.options[2].disabled = count === 2;
    if (count === 2 && setup.value === "draft") setup.value = "standard";
    landmarks.disabled = setup.value === "standard" || count > 2;
    if (landmarks.disabled) landmarks.value = "0";
    if (setup.value === "draft") {
      factions.replaceChildren(
        h("legend", {}, "Eligible factions"),
        ...roster.map(([name]) =>
          field(
            titleCase(name),
            h("input", {
              type: "checkbox",
              name: "eligible",
              value: name,
              checked:
                config.setup !== "draft" || config.factions.includes(name),
            }),
          ),
        ),
      );
      reach.textContent =
        "The game checks the draft pool and determines the order.";
      return;
    }
    const fields = Array.from({ length: count }, (_, i) =>
      field(
        `Seat ${i + 1}`,
        select(
          "faction",
          roster.map(([name, value]) => [
            name,
            `${titleCase(name)} · Reach ${value}`,
          ]),
          config.factions[i] ?? roster[i][0],
        ),
      ),
    );
    factions.replaceChildren(h("legend", {}, "Faction lineup"), ...fields);
    updateReach();
  };
  const updateReach = () => {
    const total = [...factions.querySelectorAll("select")].reduce(
      (sum, control) =>
        sum + roster.find(([name]) => name === control.value)[1],
      0,
    );
    const recommendation = { 2: 17, 3: 18, 4: 21 }[players.value];
    reach.textContent = `Lineup Reach ${total}. Recommended ${recommendation} or more.`;
  };
  players.addEventListener("change", adjust);
  setup.addEventListener("change", adjust);
  map.addEventListener("change", updateOverlays);
  factions.addEventListener("change", () => {
    if (setup.value !== "draft") updateReach();
  });
  adjust();
  return h(
    "form",
    {
      onsubmit(event) {
        event.preventDefault();
        const form = new FormData(event.currentTarget);
        update("configure", {
          players: Number(players.value),
          map: map.value,
          deck: deck.value,
          setup: setup.value,
          landmarks: Number(landmarks.value),
          factions: form.getAll(
            setup.value === "draft" ? "eligible" : "faction",
          ),
          overlays: overlays.hidden
            ? 0
            : overlayControls.reduce(
                (mask, control) => mask | Number(control.value),
                0,
              ),
        });
      },
    },
    h(
      "div",
      { class: "fields" },
      field("Players", players),
      field("Map", map),
      field("Deck", deck),
      field("Setup", setup),
      field("Landmarks", landmarks),
    ),
    overlays,
    factions,
    reach,
    h("button", {}, "Save settings"),
  );
}

function renderLobby() {
  if (!lobby || match) return;
  const { config, seats, seat, host } = lobby;
  identity.textContent = seat
    ? `Seat ${seat}${host ? " · Host" : ""}`
    : "Guest invite";
  const settingsKey = JSON.stringify(config);
  const settings = document.querySelector("[data-settings]");
  const existingSettings =
    settings?.dataset.settings === settingsKey ? settings : null;
  const selectedSeat = h(
    "ol",
    {},
    seats.map((entry, index) =>
      h(
        "li",
        {},
        `Seat ${index + 1}${config.setup === "draft" ? "" : " · " + titleCase(config.factions[index])} · ${entry.ready ? "Ready" : entry.claimed ? "Claimed" : "Open"} `,
        !seat && !entry.claimed && !lobby.started
          ? button(`Claim seat ${index + 1}`, () =>
              update("join", { seat: index + 1 }),
            )
          : null,
      ),
    ),
  );
  const lobbyPanel = panel(
    "Guest room",
    h(
      "p",
      {},
      `${titleCase(config.map)} · ${titleCase(config.deck)} deck · ${titleCase(config.setup)} setup`,
    ),
    selectedSeat,
    !seat && !lobby.started && seats.every((entry) => entry.claimed)
      ? h("p", {}, "This room is full.")
      : null,
    !seat && lobby.started
      ? h(
          "p",
          {},
          "This match has started. Reopen the invite in the browser that claimed your seat.",
        )
      : null,
    seat
      ? button(
          seats[seat - 1].ready ? "Stop being ready" : "Ready",
          () => update("ready", { ready: !seats[seat - 1].ready }),
          { disabled: lobby.started },
        )
      : null,
    host
      ? button("Start match", () => update("start", {}), {
          class: "primary",
          disabled: !seats.every((entry) => entry.ready),
        })
      : null,
    button("Copy invite", async () => {
      try {
        await navigator.clipboard.writeText(location.href);
        message("Invite copied.");
      } catch {
        message("Copy the invite from the address bar.");
      }
    }),
  );
  if (seat) localStorage.setItem("sudo.lastRoom", room);
  const focused = document.activeElement;
  app.replaceChildren(
    ...[
      lobbyPanel,
      host && !lobby.started
        ? (existingSettings ??
          h(
            "section",
            { class: "panel", "data-settings": settingsKey },
            h("h2", {}, "Match settings"),
            configuration(config),
          ))
        : null,
    ].filter(Boolean),
  );
  if (existingSettings?.contains(focused)) focused.focus();
}

async function submit(command, args, id, revision) {
  if (busy || !online) return false;
  busy = true;
  try {
    await request("/action", { id, revision, command, args });
    message("");
    await refresh();
    return true;
  } catch (error) {
    await refresh();
    message(
      error.status
        ? error.message
        : "Submission interrupted. Check the board before retrying.",
    );
    return false;
  } finally {
    busy = false;
  }
}

async function matchChoices(selection) {
  return (await request("/choices", selection)).data;
}

async function refresh() {
  if (refreshing) return;
  refreshing = true;
  try {
    if (match || (lobby?.started && lobby?.seat)) {
      const { data } = await request("/view");
      if (!match) {
        match = createMatchScreen(app, submit, matchChoices);
        identity.textContent = `Seat ${data.seat}`;
      }
      match.update(data, online);
    } else {
      const { data } = await request("/lobby");
      const changed = !lobby || lobby.revision !== data.revision;
      lobby = data;
      if (lobby.started && lobby.seat) {
        const { data: view } = await request("/view");
        match = createMatchScreen(app, submit, matchChoices);
        match.update(view);
      } else if (changed) {
        renderLobby();
      }
    }
    if (!online) message("Reconnected.");
    online = true;
    app.inert = false;
  } catch (error) {
    online = false;
    if (match) app.inert = true;
    message(
      error.status === 404
        ? error.message
        : "Connection interrupted. Reconnecting…",
    );
  } finally {
    refreshing = false;
  }
}

if (room) {
  await refresh();
  let timer;
  const poll = async () => {
    if (!busy) await refresh();
    timer = setTimeout(poll, 1500);
  };
  timer = setTimeout(poll, 1500);
  window.addEventListener("pagehide", () => clearTimeout(timer), {
    once: true,
  });
} else {
  home();
}
