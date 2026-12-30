import {
  button,
  element as h,
  field,
  panel,
  select,
  titleCase,
} from "./ui.mjs";
import { createAccountControls } from "./account.mjs";
import { createRoomData, reduceSubmission } from "./react/room-data.mjs";
import { activityClientId, requestApi } from "./api.mjs";
import {
  activityHref,
  canInviteToActivity,
  openDiscordInvite,
} from "./activity.mjs";
import { renderDesk } from "./home.mjs";
import {
  factionById,
  factions as roster,
  hasAttPack,
  isMilitant,
  rosterError,
  setupModes,
  wormPacks,
} from "./setup.mjs";

const app = document.getElementById("app");
const status = document.getElementById("status");
const identity = document.getElementById("identity");
const room = location.pathname.match(/^\/rooms\/([a-f0-9]{32})\/?$/)?.[1];
const base = room ? `/api/v1/rooms/${room}` : "/api/v1/rooms";
const roomData = room ? createRoomData(room, request) : null;
let lobby;
let match;
let busy = false;
let online = true;
let refreshing = false;
let accessEnded = false;
let retryAt = 0;
let lastUpdate = Date.now();
let revision;
let pendingSubmission = null;

function message(text = "") {
  status.textContent = text;
}

const staging =
  location.hostname === "sudo-web-staging.dbekinalkar.workers.dev";
const hasStageSession = document.cookie.split(/;\s*/).includes("sudo_stage=1");
const account = createAccountControls(
  room,
  message,
  !staging || hasStageSession,
);
const path = location.pathname.replace(/\/$/, "") || "/";

function showNavigation(current, signedIn) {
  document.querySelector(".wordmark").href = activityHref(signedIn ? "/my-rooms" : "/");
  for (const link of document.querySelectorAll(".site-nav a")) {
    const destination = link.getAttribute("href");
    link.href = activityHref(destination);
    link.hidden = signedIn && destination === "/";
    if (destination === current) link.setAttribute("aria-current", "page");
  }
}

function showStagingGate(blocked = false) {
  accessEnded = true;
  match = null;
  lobby = null;
  document.querySelector(".site-nav").hidden = true;
  const tools = document.querySelector(".site-tools");
  tools.querySelector(".account-menu").hidden = true;
  identity.textContent = "";
  app.inert = false;
  app.className = "desk";
  app.replaceChildren(
    h(
      "section",
      { class: "directory-page" },
      h("h1", {}, "SUDO staging"),
      h(
        "p",
        { class: "desk-muted" },
        blocked
          ? "This Discord account is not on the staging allowlist."
          : "Sign in with an approved Discord account to play on staging.",
      ),
      blocked ? account.signOut() : account.signIn(),
      h(
        "p",
        {},
        h(
          "a",
          { href: "https://sudo-web.dbekinalkar.workers.dev/" },
          "Play on the public server",
        ),
      ),
    ),
  );
}

async function request(path, body) {
  try {
    return await requestApi(base + path, body);
  } catch (error) {
    if (error.status === 429) retryAt = Date.now() + error.retryAfter * 1000;
    throw error;
  }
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
    return true;
  } catch (error) {
    message(error.message);
  } finally {
    busy = false;
  }
}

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
    setupModes.map(([id, name]) => [id, name]),
    config.setup,
  );
  const landmarks = select(
    "landmarks",
    [0, 1, 2].map((value) => [value, String(value)]),
    config.landmarks,
  );
  const pack = select("wormPack", wormPacks, config.wormPack ?? "base");
  const setupHelp = h("p");
  const relocate = h("input", {
    type: "checkbox",
    name: "relocateLandmark",
    checked: config.relocateLandmark,
  });
  const relocation = field(
    "Include the printed Relay or Shuttle in the landmark draw",
    relocate,
  );
  const updateRelocation = () => {
    relocation.hidden =
      !Number(landmarks.value) ||
      !["firewall", "switchboard"].includes(map.value);
    relocate.disabled = relocation.hidden;
  };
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
  const reach = h("p", { role: "status" });
  const save = h("button", {}, "Save settings");
  let fixed = config.setup === "draft" ? [] : [...config.factions];
  let eligible =
    config.setup === "draft"
      ? [...config.factions]
      : roster.slice(0, 6).map(([id]) => id);
  let editingDraft = config.setup === "draft";

  const selection = () =>
    [
      ...factions.querySelectorAll(editingDraft ? "input:checked" : "select"),
    ].map((control) => control.value);
  const selectedConfig = () => ({
    players: Number(players.value),
    map: map.value,
    deck: deck.value,
    setup: setup.value,
    landmarks: Number(landmarks.value),
    wormPack: pack.value,
    relocateLandmark: !relocate.disabled && relocate.checked,
    factions: selection(),
    overlays: overlays.hidden
      ? 0
      : overlayControls.reduce(
          (mask, control) => mask | Number(control.value),
          0,
        ),
  });
  const fallback = button("Save with Standard Setup", async () => {
    const picks = selection().filter(isMilitant);
    const saved = await update("configure", {
      ...selectedConfig(),
      setup: "standard",
      landmarks: 0,
      relocateLandmark: false,
      factions: picks.length === 2 ? picks : ["microsoft", "ibm"],
    });
    if (saved) {
      setup.value = "standard";
      adjust();
    }
  });
  const updateReach = () => {
    const current = selectedConfig();
    const error = rosterError(current);
    fallback.hidden = !(
      error &&
      current.setup === "draft" &&
      current.players === 2
    );
    save.disabled = Boolean(error);
    if (error) {
      reach.textContent =
        error +
        (fallback.hidden ? "" : " You can save a Standard match instead.");
      return;
    }
    const recommendation = { 2: 17, 3: 18, 4: 21 }[current.players];
    const total = current.factions.reduce(
      (sum, id) => sum + factionById.get(id)[2],
      0,
    );
    reach.textContent =
      current.setup === "draft"
        ? "Reach depends on the factions drafted. Recommended " +
          recommendation +
          " or more."
        : "Lineup Reach " +
          total +
          ". Recommended " +
          recommendation +
          " or more.";
  };
  const adjust = () => {
    const count = Number(players.value);
    if (factions.childElementCount) {
      if (editingDraft) eligible = selection();
      else fixed = selection();
    }
    editingDraft = setup.value === "draft";
    updateOverlays();
    landmarks.disabled = setup.value === "standard";
    if (landmarks.disabled) landmarks.value = "0";
    updateRelocation();
    setupHelp.textContent = setupModes.find(([id]) => id === setup.value)[2];
    const available = roster.filter(
      ([id]) =>
        (id !== "worm-two" || hasAttPack(pack.value)) &&
        (!editingDraft || count !== 2 || isMilitant(id)),
    );
    if (editingDraft) {
      factions.replaceChildren(
        h("legend", {}, "Eligible factions"),
        ...available.map(([id, name]) =>
          field(
            name,
            h("input", {
              type: "checkbox",
              name: "eligible",
              value: id,
              checked: eligible.includes(id),
            }),
          ),
        ),
      );
    } else {
      factions.replaceChildren(
        h("legend", {}, "Faction lineup"),
        ...Array.from({ length: count }, (_, index) =>
          field(
            "Seat " + (index + 1),
            select(
              "faction",
              available.map(([id, name, value]) => [
                id,
                name + " · Reach " + value,
              ]),
              available.some(([id]) => id === fixed[index])
                ? fixed[index]
                : available[index][0],
            ),
          ),
        ),
      );
    }
    updateReach();
  };
  players.addEventListener("change", adjust);
  setup.addEventListener("change", adjust);
  pack.addEventListener("change", adjust);
  map.addEventListener("change", () => {
    updateOverlays();
    updateRelocation();
  });
  landmarks.addEventListener("change", updateRelocation);
  factions.addEventListener("change", updateReach);
  adjust();
  return h(
    "form",
    {
      onsubmit(event) {
        event.preventDefault();
        const current = selectedConfig();
        if (!rosterError(current)) update("configure", current);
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
      field("Worm pack", pack),
    ),
    setupHelp,
    relocation,
    overlays,
    factions,
    reach,
    save,
    fallback,
  );
}

function renderLobby() {
  if (!lobby || match) return;
  const { config, seats, seat, host } = lobby;
  const copyFeedback = h("span", { class: "copy-invite-feedback", role: "status" });
  let copyTimer;
  const notifyInvite = (text) => {
    copyFeedback.textContent = text;
    clearTimeout(copyTimer);
    copyTimer = setTimeout(() => { copyFeedback.textContent = ""; }, 3000);
  };
  identity.textContent = seat
    ? `Seat ${seat}${host ? " · Host" : ""}`
    : activityClientId ? "Activity lobby" : "Guest invite";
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
        `Seat ${index + 1}${config.setup === "draft" ? "" : " · " + factionById.get(config.factions[index])?.[1]} · ${entry.ready ? "Ready" : entry.claimed ? "Claimed" : "Open"} `,
        entry.name
          ? h("bdi", { class: "seat-name" }, ` · ${entry.name}`)
          : null,
        !seat && !entry.claimed && !lobby.started
          ? button(`Claim seat ${index + 1}`, () =>
              update("join", { seat: index + 1 }),
            )
          : null,
      ),
    ),
  );
  const lobbyPanel = panel(
    "Room lobby",
    h(
      "p",
      {},
      `${titleCase(config.map)} · ${titleCase(config.deck)} deck · ${setupModes.find(([id]) => id === config.setup)?.[1]} setup`,
    ),
    selectedSeat,
    !seat && !lobby.started && seats.every((entry) => entry.claimed)
      ? h("p", {}, "This room is full.")
      : null,
    !seat && lobby.started
      ? h(
          "p",
          {},
          activityClientId
            ? "This match has started. Go to My rooms to resume a match you joined."
            : "This match has started. Reopen the invite in your guest browser or sign in to a linked account.",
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
    canInviteToActivity(room)
      ? button("Invite in Discord", async ({ currentTarget }) => {
          currentTarget.disabled = true;
          try {
            await openDiscordInvite();
          } catch {
            notifyInvite("Discord couldn’t open the invite. You can share the room code.");
          } finally {
            currentTarget.disabled = false;
          }
        })
      : null,
    h(
      "span",
      { class: "copy-invite-control" },
      button(activityClientId ? "Copy room code" : "Copy invite", async () => {
        try {
          await navigator.clipboard.writeText(activityClientId ? room : location.href);
          notifyInvite(activityClientId ? "Room code copied" : "Invite copied");
        } catch {
          notifyInvite(activityClientId ? `Room code ${room}` : "Copy the invite from the address bar");
        }
      }),
      copyFeedback,
    ),
  );
  if (seat && !activityClientId) localStorage.setItem("sudo.lastRoom", room);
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

async function submit(command, args, revision) {
  if (busy || !online) return false;
  busy = true;
  const attempt = reduceSubmission(pendingSubmission, {
    type: "stage", command, args, revision, generateId: () => crypto.randomUUID(),
  });
  pendingSubmission = attempt;
  try {
    await request("/action", attempt);
    pendingSubmission = reduceSubmission(pendingSubmission, { type: "settled", id: attempt.id });
    message("");
    await refresh();
    return true;
  } catch (error) {
    if (error.status >= 400 && error.status < 500 && error.status !== 429)
      pendingSubmission = reduceSubmission(pendingSubmission, { type: "settled", id: attempt.id });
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

function noteRevision(next) {
  if (revision !== next) lastUpdate = Date.now();
  revision = next;
  pendingSubmission = reduceSubmission(pendingSubmission, { type: "revision", revision: next });
}

async function refresh() {
  if (refreshing || accessEnded || Date.now() < retryAt) return;
  refreshing = true;
  try {
    if (match || (lobby?.started && lobby?.seat)) {
      const data = await roomData.view();
      noteRevision(data.revision);
      if (!match) {
        const { createMatchScreen } = await import("./match.mjs");
        match = createMatchScreen(app, submit, matchChoices, account);
        identity.textContent = `Seat ${data.seat}`;
      }
      match.update(data, online);
    } else {
      const data = await roomData.lobby(!lobby);
      const changed =
        !lobby ||
        lobby.revision !== data.revision ||
        lobby.seats.some(
          (entry, index) => entry.name !== data.seats[index]?.name,
        );
      lobby = data;
      if (lobby.started && lobby.seat) {
        const view = await roomData.view();
        const { createMatchScreen } = await import("./match.mjs");
        match = createMatchScreen(app, submit, matchChoices, account);
        noteRevision(view.revision);
        match.update(view);
      } else if (changed) {
        noteRevision(data.revision);
        renderLobby();
      }
    }
    if (!online) message("Reconnected.");
    online = true;
    app.inert = false;
  } catch (error) {
    online = false;
    if (
      staging &&
      error.message === "This Discord account is not on the staging allowlist."
    ) {
      showStagingGate(true);
    } else if (staging && error.status === 401) {
      showStagingGate();
    } else if ([403, 404].includes(error.status)) {
      accessEnded = true;
      roomData.clear();
      match = null;
      lobby = null;
      app.classList.remove("match-app");
      app.inert = false;
      app.replaceChildren(h("a", { href: activityHref("/") }, "Return home"));
      identity.textContent = "";
      message(error.message);
    } else {
      if (match) app.inert = true;
      message(
        error.status === 429
          ? error.message
          : "Connection interrupted. Reconnecting…",
      );
    }
  } finally {
    refreshing = false;
  }
}

const stagingSession = staging ? await account.ready : null;
if (staging && !stagingSession?.stagingAllowed) {
  showStagingGate(Boolean(stagingSession?.signedIn));
} else if (room) {
  void account.ready.then((session) => {
    roomData.updateIdentity(session?.discordId ?? null);
    showNavigation(path, Boolean(session?.signedIn));
  });
  let timer;
  let closed = false;
  const schedule = () => {
    clearTimeout(timer);
    if (accessEnded || closed) return;
    const idle = Date.now() - lastUpdate > 60000;
    const delay = document.hidden ? 30000 : idle && online ? 15000 : 2000;
    timer = setTimeout(poll, Math.max(delay, retryAt - Date.now()));
  };
  async function poll() {
    if (!busy) await refresh();
    schedule();
  }
  await poll();
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) schedule();
    else {
      clearTimeout(timer);
      void poll();
    }
  });
  window.addEventListener("pagehide", () => {
    closed = true;
    roomData.clear();
    clearTimeout(timer);
  });
  window.addEventListener("pageshow", (event) => {
    if (!event.persisted) return;
    closed = false;
    void poll();
  });
} else {
  const session = await account.ready;
  const signedIn = Boolean(session?.signedIn);
  const current = path === "/" && signedIn ? "/my-rooms" : path;
  if (current !== path) history.replaceState(history.state, "", activityHref(current));
  showNavigation(current, signedIn);
  renderDesk(app, current, session, message, account.signIn);
}
