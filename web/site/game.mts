import { element as h } from "./ui.mjs";
import { createAccountControls } from "./account.mjs";
import { createRoomData, createRoomEvents, reduceSubmission } from "./react/room-data.mjs";
import { mountLobby, mountSite, mountStagingGate } from "./react/site-routes.mjs";
import { activityClientId, apiFailure, requestApi } from "./api.mjs";
import { activityHref, canInviteToActivity, hasLaunch, openDiscordInvite, openSharedRoom } from "./activity.mjs";
import { factions, hasAttPack, isMilitant, rosterError, setupModes, wormPacks } from "./setup.mjs";

import type { Account, Action, ActionMenu, ChoiceQuery, LegalChoices, Lobby, MatchProjection, Rooms } from "../client/protocol.js";
import type { RoomChange } from "../client/room-events.js";
import type { createMatchScreen as createMatch } from "./match.mjs";

function required<T extends HTMLElement>(selector: string): T {
  const element = document.querySelector<T>(selector);
  if (!element) throw new Error(`Missing page element: ${selector}`);
  return element;
}

const root = required("#app");
const status = required("#status");
const identity = required("#identity");
const nav = required(".site-nav");
const wordmark = required<HTMLAnchorElement>(".wordmark");
const staging = location.hostname === "sudo-web-staging.dbekinalkar.workers.dev";
const hasStageSession = document.cookie.split(/;\s*/).includes("sudo_stage=1");
const message = (text = "") => { status.textContent = text; };
const account = createAccountControls(message, !staging || hasStageSession);
let stopSite: ReturnType<typeof mountSite> | null;

function showStagingGate(blocked = false) {
  stopSite?.();
  stopSite = null;
  nav.hidden = true;
  required(".site-tools .account-menu").hidden = true;
  identity.textContent = "";
  root.inert = false;
  root.className = "desk";
  account.showHeaderNotifications(true);
  mountStagingGate(root, blocked, account);
}

function openRoom(room: string, app: HTMLElement, session: Account | null) {
  root.className = "";
  account.showHeaderNotifications(false);
  message();
  const base = `/api/v1/rooms/${room}`;
  const roomData = createRoomData(room, request);
  roomData.updateIdentity(session?.discordId ?? null);
  let lobby: Lobby | null = null;
  let lobbyView: ReturnType<typeof mountLobby> | null = null;
  let match: ReturnType<typeof createMatch> | null = null;
  let revision = 0;
  let scope: RoomChange["scope"] | undefined;
  let busy = false;
  let online = false;
  let connectionInterrupted = false;
  let refreshing: Promise<void> | undefined;
  let readRequested = false;
  let pendingChange: RoomChange | undefined;
  let generation = 0;
  let accessEnded = false;
  let retryAt = 0;
  let pendingSubmission: Action | null = null;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let closed = false;
  let disposed = false;
  let renderedRevision: number | undefined;
  let catchUp = false;
  let lastInput = performance.now();
  const isAsync = () => lobby?.config?.asynchronous === true;
  const collapsed = () => document.documentElement.hasAttribute("data-discord-collapsed");
  const paused = () => isAsync() && !collapsed() &&
    (document.hidden || performance.now() - lastInput > 60_000);
  const events = createRoomEvents(base + "/events", onRoomEvent, onRoomDisconnect, () => retryAt);

  function enterMatch(createMatchScreen: typeof createMatch) {
    lobbyView?.unmount();
    lobbyView = null;
    account.showHeaderNotifications(false);
    match = createMatchScreen(app, submit, matchChoices, account, root,
      lobby?.seats?.map(({ name }) => name));
    return match;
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

  async function request<T = unknown>(path: string, body?: unknown) {
    try {
      return await requestApi<T>(base + path, body);
    } catch (error) {
      const failure = apiFailure(error);
      if (failure?.status === 429) retryAt = Date.now() + failure.retryAfter * 1000;
      throw error;
    }
  }

  async function update(operation: string, body: unknown) {
    if (disposed || busy || !online) return;
    busy = true;
    message("");
    try {
      const { data } = await request<Lobby>(`/${operation}`, body);
      if (disposed) return;
      // A lobby read that began before the mutation may still be in flight.
      generation++;
      lobby = data;
      await refresh();
      if (!match) renderLobby();
      return true;
    } catch (error) {
      message(error instanceof Error ? error.message : String(error));
    } finally {
      busy = false;
      drainEvents();
    }
  }

  async function submit(command: string, args: string[], revision: number) {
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
      const failure = apiFailure(error);
      if (failure && failure.status >= 400 && failure.status < 500 && failure.status !== 429)
        pendingSubmission = reduceSubmission(pendingSubmission, { type: "settled", id: attempt.id });
      await refresh();
      message(
        failure?.status
          ? failure.message
          : "Submission interrupted. Check the board before retrying.",
      );
      return false;
    } finally {
      busy = false;
      drainEvents();
    }
  }

  const matchChoices = {
    async query(selection: ChoiceQuery & { command: string }) {
      return (await request<LegalChoices>("/choices", selection)).data;
    },
    async menu(revision: number) {
      return (await request<ActionMenu>("/choices", { revision })).data;
    },
  };

  function noteRevision(nextScope: RoomChange["scope"], next: number) {
    scope = nextScope;
    revision = next;
    if (scope === "match")
      pendingSubmission = reduceSubmission(pendingSubmission, { type: "revision", revision: next });
  }

  function active() {
    return !disposed && !closed && !accessEnded;
  }

  async function displayMatch(view: MatchProjection, current: () => boolean) {
    if (!match) return;
    const previous = Math.max(renderedRevision ?? -1, view.seenRevision ?? -1);
    if (isAsync() && !collapsed() && previous >= 0 && previous < view.revision &&
        (catchUp || connectionInterrupted || renderedRevision === undefined || view.revision > previous + 1)) {
      online = false;
      const { data: history } = await request<MatchProjection[]>(
        `/history?after=${previous}&before=${view.revision}`,
      );
      if (!current() || paused() || collapsed()) return;
      await match.catchUp(history, view, (revision) => {
        if (current() && !document.hidden && !collapsed()) {
          renderedRevision = revision;
          void request("/seen", { revision }).catch(() => {});
        }
      });
    } else {
      match.update(view, online && !collapsed());
    }
    if (!isAsync() || !current()) return;
    if (document.hidden || collapsed() || paused()) {
      catchUp = true;
      return;
    }
    catchUp = false;
    renderedRevision = view.revision;
    if (view.seenRevision == null || view.revision > view.seenRevision) {
      requestAnimationFrame(() => requestAnimationFrame(() => {
        if (current() && !document.hidden && !collapsed())
          void request("/seen", { revision: view.revision }).catch(() => {});
      }));
    }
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
          match = enterMatch(createMatchScreen);
          identity.textContent = `Seat ${data.seat}`;
        }
        await displayMatch(data, current);
        if (!current()) return;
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
          match = enterMatch(createMatchScreen);

          noteRevision("match", view.revision);
          await displayMatch(view, current);
          if (!current()) return;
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
      const failure = apiFailure(error);
      if (
        staging &&
        failure?.message === "This Discord account is not on the staging allowlist."
      ) {
        showStagingGate(true);
      } else if (staging && failure?.status === 401) {
        showStagingGate();
      } else if (failure && [403, 404].includes(failure.status)) {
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
        message(failure.message);
      } else {
        if (!lobby && !match) events.follow("unknown");
        events.reconnect();
        onRoomDisconnect();
        if (failure?.status === 429) message(failure.message);
      }
    }
  }

  function isNew(change?: RoomChange) {
    if (!change) return false;
    return change.scope === scope
      ? change.revision > revision
      : change.scope === "match";
  }

  function onRoomEvent(change?: RoomChange) {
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

  function onRoomDisconnect(code?: number) {
    if (!active()) return;
    online = false;
    connectionInterrupted = true;
    message("Connection interrupted. Reconnecting…");
    // A lease renewal or room closure warrants one check of the HTTP session.
    // Transport failures wait for a successful socket upgrade.
    if (code !== undefined && [4001, 4003, 4004].includes(code)) onRoomEvent();
  }

  function drainEvents() {
    clearTimeout(timer);
    if (!active() || busy || refreshing || !(readRequested || isNew(pendingChange))) return;
    if (paused()) {
      catchUp = true;
      return;
    }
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
      while (active() && !paused() && Date.now() >= retryAt && (readRequested || isNew(pendingChange))) {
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

  const interaction = () => {
    const wasPaused = paused();
    lastInput = performance.now();
    if (!wasPaused) return;
    catchUp = true;
    online = false;
    onRoomEvent();
  };
  const visibility = () => {
    if (document.hidden) {
      if (isAsync()) catchUp = true;
      return;
    }
    lastInput = performance.now();
    events.wake();
    onRoomEvent();
  };
  const layout = new MutationObserver(() => {
    if (isAsync()) catchUp = true;
    visibility();
  });
  layout.observe(document.documentElement, { attributes: true, attributeFilter: ["data-discord-collapsed"] });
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
  const restore = (event: PageTransitionEvent) => {
    if (!event.persisted) return;
    closed = false;
    lastInput = performance.now();
    clearTimeout(timer);
    void refresh();
  };
  void refresh();
  document.addEventListener("visibilitychange", visibility);
  document.addEventListener("pointerdown", interaction, true);
  document.addEventListener("keydown", interaction, true);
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
    document.removeEventListener("pointerdown", interaction, true);
    document.removeEventListener("keydown", interaction, true);
    layout.disconnect();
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
    const redirect = response.headers.get("Location");
    if (!redirect) throw new Error("The server did not return a room location.");
    return redirect;
  },
  openActivityRoom: openSharedRoom,
  async listRooms(cursor) {
    const { data } = await requestApi<Rooms>("/api/v1/rooms" + (cursor ? `?after=${cursor}` : ""));
    return { ...data, next: data.next ?? null };
  },
  openRoom: (room, app) => openRoom(room, app, session ?? null),
  app: root,
  nav,
  wordmark,
});
