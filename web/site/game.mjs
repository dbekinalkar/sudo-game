import { element as h } from "./ui.mjs";
import { createAccountControls } from "./account.mjs";
import { createRoomData, createRoomEvents, reduceSubmission } from "./react/room-data.mjs";
import { mountLobby, mountSite, mountStagingGate } from "./react/site-routes.mjs";
import { activityClientId, requestApi } from "./api.mjs";
import { activityHref, canInviteToActivity, hasLaunch, openDiscordInvite, openSharedRoom } from "./activity.mjs";
import { factions, hasAttPack, isMilitant, rosterError, setupModes, wormPacks } from "./setup.mjs";

const root = document.getElementById("app");
const status = document.getElementById("status");
const identity = document.getElementById("identity");
const nav = document.querySelector(".site-nav");
const wordmark = document.querySelector(".wordmark");
const staging = location.hostname === "sudo-web-staging.dbekinalkar.workers.dev";
const hasStageSession = document.cookie.split(/;\s*/).includes("sudo_stage=1");
const message = (text = "") => { status.textContent = text; };
const account = createAccountControls(message, !staging || hasStageSession);
let stopSite;

function showStagingGate(blocked = false) {
  stopSite?.();
  stopSite = null;
  nav.hidden = true;
  document.querySelector(".site-tools .account-menu").hidden = true;
  identity.textContent = "";
  root.inert = false;
  root.className = "desk";
  account.showHeaderNotifications(true);
  mountStagingGate(root, blocked, account);
}

function openRoom(room, app, session) {
  root.className = "";
  account.showHeaderNotifications(false);
  message();
  const base = `/api/v1/rooms/${room}`;
  const roomData = createRoomData(room, request);
  roomData.updateIdentity(session?.discordId ?? null);
  let lobby, lobbyView, match, revision, scope;
  let busy = false;
  let online = false;
  let connectionInterrupted = false;
  let refreshing;
  let readRequested = false;
  let pendingChange;
  let generation = 0;
  let accessEnded = false;
  let retryAt = 0;
  let pendingSubmission = null;
  let timer;
  let closed = false;
  let disposed = false;
  const events = createRoomEvents(base + "/events", onRoomEvent, onRoomDisconnect, () => retryAt);

  function enterMatch(createMatchScreen) {
    lobbyView?.unmount();
    lobbyView = null;
    account.showHeaderNotifications(false);
    match = createMatchScreen(app, submit, matchChoices, account, root);
  }

  function renderLobby() {
    if (disposed || !lobby || match) return;
    account.showHeaderNotifications(true);
    const { seat, host } = lobby;
    identity.textContent = seat
      ? `Seat ${seat}${host ? " · Host" : ""}`
      : activityClientId ? "Activity lobby" : "Guest invite";
    if (seat && !activityClientId) localStorage.setItem("sudo.lastRoom", room);
    lobbyView ??= mountLobby(app, {
      room,
      activity: Boolean(activityClientId),
      discordInvite: canInviteToActivity(room) ? openDiscordInvite : null,
      update,
      rules: {
        roster: factions, packs: wormPacks, modes: setupModes, hasAttPack, isMilitant, rosterError,
      },
    });
    lobbyView.render(lobby);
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
    if (disposed || busy || !online) return;
    busy = true;
    message("");
    try {
      const { data } = await request(`/${operation}`, body);
      if (disposed) return;
      // A lobby read that began before the mutation may still be in flight.
      generation++;
      lobby = data;
      await refresh();
      if (!match) renderLobby();
      return true;
    } catch (error) {
      message(error.message);
    } finally {
      busy = false;
      drainEvents();
    }
  }

  async function submit(command, args, revision) {
    if (disposed || busy || !online) return false;
    busy = true;
    const attempt = reduceSubmission(pendingSubmission, {
      type: "stage", command, args, revision, generateId: () => crypto.randomUUID(),
    });
    pendingSubmission = attempt;
    try {
      await request("/action", attempt);
      if (disposed) return false;
      pendingSubmission = reduceSubmission(pendingSubmission, { type: "settled", id: attempt.id });
      message("");
      await refresh();
      return true;
    } catch (error) {
      if (disposed) return false;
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
      drainEvents();
    }
  }

  async function matchChoices(selection) {
    return (await request("/choices", selection)).data;
  }

  function noteRevision(nextScope, next) {
    scope = nextScope;
    revision = next;
    if (scope === "match")
      pendingSubmission = reduceSubmission(pendingSubmission, { type: "revision", revision: next });
  }

  function active() {
    return !disposed && !closed && !accessEnded;
  }

  async function readSnapshot() {
    const started = generation;
    const current = () => active() && started === generation;
    try {
      if (match || (lobby?.started && lobby?.seat)) {
        const data = await roomData.view();
        if (!current()) return;
        noteRevision("match", data.revision);
        if (!match) {
          const { createMatchScreen } = await import("./match.mjs");
          if (!current()) return;
          enterMatch(createMatchScreen);
          identity.textContent = `Seat ${data.seat}`;
        }
        match.update(data, online);
        events.follow(data.seat);
      } else {
        const data = await roomData.lobby(!lobby);
        if (!current()) return;
        const changed =
          !lobby ||
          lobby.revision !== data.revision ||
          lobby.seat !== data.seat ||
          lobby.seats?.some(
            (entry, index) => entry.name !== data.seats?.[index]?.name,
          );
        lobby = data;
        if (lobby.started && lobby.seat) {
          const view = await roomData.view();
          const { createMatchScreen } = await import("./match.mjs");
          if (!current()) return;
          enterMatch(createMatchScreen);

          noteRevision("match", view.revision);
          match.update(view);
          events.follow(view.seat);
        } else {
          noteRevision("lobby", data.revision);
          if (changed) renderLobby();
          events.follow(data.started ? null : data.seat);
        }
      }
      online = events.connected || !connectionInterrupted || Boolean(lobby?.started && !lobby.seat);
      if (online && connectionInterrupted) message("Reconnected.");
      if (online) connectionInterrupted = false;
      events.synchronized();
    } catch (error) {
      if (!current()) return;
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
        events.follow(null);
        roomData.clear();
        match?.dispose();
        lobbyView?.unmount();
        lobbyView = null;
        match = null;
        lobby = null;
        root.classList.remove("match-app");
        root.inert = false;
        account.showHeaderNotifications(true);
        app.replaceChildren(h("a", { href: activityHref("/") }, "Return home"));
        identity.textContent = "";
        message(error.message);
      } else {
        if (!lobby && !match) events.follow("unknown");
        events.reconnect();
        onRoomDisconnect();
        if (error.status === 429) message(error.message);
      }
    }
  }

  function isNew(change) {
    if (!change) return false;
    return change.scope === scope
      ? change.revision > revision
      : change.scope === "match";
  }

  function onRoomEvent(change) {
    if (!active()) return;
    if (!change) readRequested = true;
    else if (isNew(change) && (
      !pendingChange ||
      (pendingChange.scope === change.scope
        ? pendingChange.revision < change.revision
        : change.scope === "match")
    )) pendingChange = change;
    drainEvents();
  }

  function onRoomDisconnect(code) {
    if (!active()) return;
    online = false;
    connectionInterrupted = true;
    message("Connection interrupted. Reconnecting…");
    // A lease renewal or room closure warrants one check of the HTTP session.
    // Transport failures wait for a successful socket upgrade.
    if ([4001, 4003, 4004].includes(code)) onRoomEvent();
  }

  function drainEvents() {
    clearTimeout(timer);
    if (!active() || busy || refreshing || !(readRequested || isNew(pendingChange))) return;
    if (Date.now() < retryAt)
      timer = setTimeout(drainEvents, retryAt - Date.now());
    else void refresh(false);
  }

  function refresh(force = true) {
    if (force) readRequested = true;
    if (refreshing) return refreshing;
    if (!active() || Date.now() < retryAt) {
      drainEvents();
      return;
    }
    refreshing = (async () => {
      while (active() && Date.now() >= retryAt && (readRequested || isNew(pendingChange))) {
        readRequested = false;
        pendingChange = undefined;
        await readSnapshot();
      }
    })().finally(() => {
      refreshing = undefined;
      drainEvents();
    });
    return refreshing;
  }

  const visibility = () => {
    if (document.hidden) return;
    events.wake();
    onRoomEvent();
  };
  const networkLost = () => {
    events.reconnect();
    onRoomDisconnect();
  };
  const hide = () => {
    closed = true;
    generation++;
    events.follow(null);
    roomData.clear();
    clearTimeout(timer);
  };
  const restore = (event) => {
    if (!event.persisted) return;
    closed = false;
    clearTimeout(timer);
    void refresh();
  };
  void refresh();
  document.addEventListener("visibilitychange", visibility);
  window.addEventListener("pagehide", hide);
  window.addEventListener("pageshow", restore);
  window.addEventListener("online", visibility);
  window.addEventListener("offline", networkLost);
  window.addEventListener("sudo:signout", hide);
  return () => {
    disposed = true;
    events.follow(null);
    clearTimeout(timer);
    roomData.clear();
    document.removeEventListener("visibilitychange", visibility);
    window.removeEventListener("pagehide", hide);
    window.removeEventListener("pageshow", restore);
    window.removeEventListener("online", visibility);
    window.removeEventListener("offline", networkLost);
    window.removeEventListener("sudo:signout", hide);
    root.classList.remove("match-app");
    root.inert = false;
    account.showHeaderNotifications(true);
    identity.textContent = "";
    message();
    queueMicrotask(() => {
      match?.dispose();
      lobbyView?.unmount();
    });
  };
}

const session = await account.ready;
if (staging && !session?.stagingAllowed) showStagingGate(Boolean(session?.signedIn));
else stopSite = mountSite({
  account: session ?? null,
  activity: Boolean(activityClientId),
  hasLaunch,
  href: activityHref,
  notify: message,
  signIn: account.signIn,
  async createRoom() {
    const { response } = await requestApi("/api/v1/rooms", {});
    return response.headers.get("Location");
  },
  openActivityRoom: openSharedRoom,
  async listRooms(cursor) {
    return (await requestApi("/api/v1/rooms" + (cursor ? `?after=${cursor}` : ""))).data;
  },
  openRoom: (room, app) => openRoom(room, app, session),
  app: root,
  nav,
  wordmark,
});
