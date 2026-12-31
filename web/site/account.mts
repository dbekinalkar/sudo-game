import { element as h } from "./ui.mts";
import { mountAccountMenu, mountNotifications } from "./react/site-routes.mjs";
import { requestApi } from "./api.mts";
import type { Account } from "../client/protocol.ts";

const endpoint = "/api/v1/auth";
const signoutEvent = "sudo:signout";
const outcomes = new Map([
  ["linked", "Discord linked. Your seat stays yours."],
  ["signed-in", "Signed in with Discord."],
  ["profile-updated", "Discord profile refreshed."],
  [
    "profile-mismatch",
    "Use the Discord account you’re already signed in with to refresh this profile.",
  ],
  [
    "conflict",
    "This Discord account or guest profile is already linked elsewhere. Your current seat is unchanged.",
  ],
  ["expired", "Discord authorization expired. Please try again."],
  ["cancelled", "Discord authorization cancelled."],
  ["not-allowed", "This Discord account is not on the staging allowlist."],
  ["failed", "Discord authorization failed. Please try again."],
]);

function createNotifications() {
  const key = "sudo:account-notifications";
  const url = new URL(location.href);
  const outcome = outcomes.get(url.searchParams.get("discord") ?? "");
  if (url.searchParams.has("discord")) {
    url.searchParams.delete("discord");
    history.replaceState(history.state, "", url);
  }

  let pending: string[] = [];
  try {
    const saved = JSON.parse(sessionStorage.getItem(key) ?? "null");
    if (Array.isArray(saved))
      pending = saved.filter((entry) => typeof entry === "string");
  } catch {
    // Keep notifications for the current screen when storage is unavailable.
  }
  function save() {
    try {
      if (pending.length) sessionStorage.setItem(key, JSON.stringify(pending));
      else sessionStorage.removeItem(key);
    } catch {
      // Storage restrictions do not block the notification controls.
    }
  }
  if (outcome) {
    pending.unshift(outcome);
    save();
  }

  const drawers: Array<(items: string[]) => void> = [];
  function drawer() {
    const details = h("details", { class: "account-notice", open: Boolean(outcome) });
    details.addEventListener("keydown", (event) => {
      if (event.key !== "Escape" || !details.open) return;
      event.preventDefault();
      event.stopPropagation();
      details.open = false;
      details.querySelector("summary")?.focus();
    });
    const render = mountNotifications(details, (index) => {
      pending.splice(index, 1);
      save();
      for (const update of drawers) update(pending);
      const buttons = details.querySelectorAll<HTMLButtonElement>(".notice-list button");
      (buttons[Math.min(index, buttons.length - 1)] ?? details.querySelector("summary"))?.focus();
    });
    drawers.push(render);
    return details;
  }
  const headerNotice = drawer();
  const matchNotice = drawer();
  for (const render of drawers) render(pending);
  return { headerNotice, matchNotice };
}

export function createAccountControls(message: (text: string) => void, checkSession = true) {
  const accountChanges = typeof BroadcastChannel === "undefined"
    ? null
    : new BroadcastChannel("sudo:account");
  accountChanges?.addEventListener("message", ({ data }) => {
    if (data !== signoutEvent) return;
    window.dispatchEvent(new Event(signoutEvent));
    location.reload();
  });
  const destination = () => {
    const page = location.pathname.replace(/\/$/, "");
    return /^\/rooms\/[a-f0-9]{32}$/.test(page) || ["/my-rooms", "/lobbies"].includes(page) ? page : "/";
  };
  const menu = h("details", { class: "account-menu", hidden: true });
  const matchMenu = h("details", { class: "account-menu", hidden: true });
  const tools = document.querySelector(".site-tools");
  const { headerNotice, matchNotice } = createNotifications();
  headerNotice.hidden = /^\/rooms\/[a-f0-9]{32}\/?$/.test(location.pathname);
  tools?.append(menu, headerNotice);
  for (const [account, notifications] of [
    [menu, headerNotice],
    [matchMenu, matchNotice],
  ]) {
    account.addEventListener("toggle", () => {
      if (account.open) notifications.open = false;
    });
    notifications.addEventListener("toggle", () => {
      if (notifications.open) account.open = false;
    });
  }

  async function request<T = unknown>(path = "", data?: unknown) {
    return (await requestApi<T>(endpoint + path, data)).data;
  }

  async function authorize(mode = "signin") {
    const returnTo = destination();
    const { authorize: url, resume } = await request<{ authorize?: string; resume?: boolean }>("/discord/start", { mode, returnTo });
    if (resume) location.replace(returnTo);
    else if (url) location.assign(url);
  }

  async function signOut() {
    await request("/signout", {});
    window.dispatchEvent(new Event(signoutEvent));
    accountChanges?.postMessage(signoutEvent);
    location.replace(destination());
  }

  const commands = {
    signIn: () => authorize(),
    refresh: () => authorize("refresh"),
    signOut,
    notify: message,
  };
  const renderHeader = mountAccountMenu(menu, commands);
  const renderMatch = mountAccountMenu(matchMenu, commands);

  const ready = (checkSession ? request<Account>() : Promise.resolve(null))
    .then((data) => {
      if (!data) return null;
      renderHeader(data);
      renderMatch(data);
      return data;
    })
    .catch(() => {
      // Account availability is independent of room play.
    });
  return {
    matchMenu,
    matchNotice,
    showHeaderNotifications(visible: boolean) {
      headerNotice.hidden = !visible;
    },
    ready,
    ...commands,
  };
}
