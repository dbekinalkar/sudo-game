import { element as h } from "./ui.mjs";
import { createAccountControls } from "./account.mjs";
import { createRoomData, reduceSubmission } from "./react/room-data.mjs";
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
  let lobby, lobbyView, match, revision;
  let busy = false;
  let online = true;
  let refreshing = false;
  let accessEnded = false;
  let retryAt = 0;
  let lastUpdate = Date.now();
  let pendingSubmission = null;
  let timer;
  let closed = false;
  let disposed = false;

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
    if (disposed || refreshing || accessEnded || Date.now() < retryAt) return;
    refreshing = true;
    try {
      if (match || (lobby?.started && lobby?.seat)) {
        const data = await roomData.view();
        if (disposed) return;
        noteRevision(data.revision);
        if (!match) {
          const { createMatchScreen } = await import("./match.mjs");
          if (disposed) return;
          enterMatch(createMatchScreen);

          identity.textContent = `Seat ${data.seat}`;
        }
        match.update(data, online);
      } else {
        const data = await roomData.lobby(!lobby);
        if (disposed) return;
        const changed =
          !lobby ||
          lobby.revision !== data.revision ||
          lobby.seats?.some(
            (entry, index) => entry.name !== data.seats?.[index]?.name,
          );
        lobby = data;
        if (lobby.started && lobby.seat) {
          const view = await roomData.view();
          const { createMatchScreen } = await import("./match.mjs");
          if (disposed) return;
          enterMatch(createMatchScreen);

          noteRevision(view.revision);
          match.update(view);
        } else if (changed) {
          noteRevision(data.revision);
          renderLobby();
        }
      }
      if (!online) message("Reconnected.");
      online = true;
      root.inert = false;
    } catch (error) {
      if (disposed) return;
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
        if (match) root.inert = true;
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

  const schedule = () => {
    clearTimeout(timer);
    if (accessEnded || closed || disposed) return;
    const idle = Date.now() - lastUpdate > 60000;
    const delay = document.hidden ? 30000 : idle && online ? 15000 : 2000;
    timer = setTimeout(poll, Math.max(delay, retryAt - Date.now()));
  };
  async function poll() {
    if (!busy && !disposed) await refresh();
    schedule();
  }
  const visibility = () => {
    if (document.hidden) schedule();
    else {
      clearTimeout(timer);
      void poll();
    }
  };
  const hide = () => {
    closed = true;
    roomData.clear();
    clearTimeout(timer);
  };
  const restore = (event) => {
    if (!event.persisted) return;
    closed = false;
    clearTimeout(timer);
    void poll();
  };
  void poll();
  document.addEventListener("visibilitychange", visibility);
  window.addEventListener("pagehide", hide);
  window.addEventListener("pageshow", restore);
  return () => {
    disposed = true;
    clearTimeout(timer);
    roomData.clear();
    document.removeEventListener("visibilitychange", visibility);
    window.removeEventListener("pagehide", hide);
    window.removeEventListener("pageshow", restore);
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
