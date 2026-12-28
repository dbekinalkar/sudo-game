import { button, element as h } from "./ui.mjs";
import { requestApi } from "./api.mjs";

const endpoint = "/api/v1/auth";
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
  const outcome = outcomes.get(url.searchParams.get("discord"));
  if (url.searchParams.has("discord")) {
    url.searchParams.delete("discord");
    history.replaceState(history.state, "", url);
  }

  let pending = [];
  try {
    const saved = JSON.parse(sessionStorage.getItem(key));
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

  const drawers = [];
  function drawer() {
    const badge = h("span", { class: "notice-badge", "aria-hidden": "true" });
    const trigger = h(
      "summary",
      { class: "notice-trigger" },
      h("img", {
        src: "/assets/icons/ui/bell.svg",
        alt: "",
        width: 20,
        height: 20,
      }),
      badge,
    );
    const content = h("div", { class: "notice-content" });
    const count = h("span", { class: "notice-count" });
    const details = h(
      "details",
      { class: "account-notice", open: Boolean(outcome) },
      trigger,
      h(
        "div",
        { class: "notice-options" },
        h(
          "div",
          { class: "notice-heading" },
          h("h2", {}, "Notifications"),
          count,
        ),
        content,
      ),
    );
    details.addEventListener("keydown", (event) => {
      if (event.key !== "Escape" || !details.open) return;
      event.preventDefault();
      event.stopPropagation();
      details.open = false;
      trigger.focus();
    });
    drawers.push({ content, trigger, badge, count });
    return details;
  }

  function render() {
    for (const { content, trigger, badge, count } of drawers) {
      trigger.setAttribute(
        "aria-label",
        `Notifications, ${pending.length} pending`,
      );
      badge.hidden = pending.length === 0;
      badge.textContent = pending.length > 99 ? "99+" : String(pending.length);
      count.textContent = `${pending.length} pending`;
      content.replaceChildren(
        pending.length
          ? h(
              "ul",
              { class: "notice-list" },
              pending.map((text, index) =>
                h(
                  "li",
                  {},
                  h("p", { role: "status" }, text),
                  button(
                    "Dismiss",
                    () => {
                      pending.splice(index, 1);
                      save();
                      render();
                      const remaining = content.querySelectorAll("button");
                      (
                        remaining[Math.min(index, remaining.length - 1)] ??
                        trigger
                      ).focus();
                    },
                    { class: "quiet-button" },
                  ),
                ),
              ),
            )
          : h(
              "p",
              { class: "notice-empty" },
              h(
                "span",
                { class: "notice-sleep", "aria-hidden": "true" },
                "Zzz",
              ),
              "No notifications",
            ),
      );
    }
  }

  const headerNotice = drawer();
  const matchNotice = drawer();
  render();
  return { headerNotice, matchNotice };
}

export function createAccountControls(room, message, checkSession = true) {
  const page = location.pathname.replace(/\/$/, "");
  const returnTo = room
    ? `/rooms/${room}`
    : ["/my-rooms", "/lobbies"].includes(page)
      ? page
      : "/";
  const menu = h("details", { class: "account-menu", hidden: true });
  const matchMenu = h("details", { class: "account-menu", hidden: true });
  const tools = document.querySelector(".site-tools");
  const { headerNotice, matchNotice } = createNotifications();
  tools.append(menu, headerNotice);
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

  async function request(path = "", data) {
    return (await requestApi(endpoint + path, data)).data;
  }

  let busy = false;
  function control(label, action) {
    return button(label, async (event) => {
      if (busy) return;
      busy = true;
      const target = event.currentTarget;
      target.disabled = true;
      try {
        await action();
      } catch (error) {
        message(error.message || "Account request failed. Please try again.");
      } finally {
        target.disabled = false;
        busy = false;
      }
    });
  }

  async function authorize(mode = "signin") {
    const { authorize: url, resume } = await request("/discord/start", {
      mode,
      returnTo,
    });
    if (resume) location.replace(returnTo);
    else location.assign(url);
  }

  async function signOut() {
    await request("/signout", {});
    location.replace(returnTo);
  }

  function render(
    container,
    { discord, signedIn, guest, linked, discordUsername, discordAvatar },
  ) {
    container.hidden = false;
    const description = signedIn
      ? ""
      : !discord
        ? "You’re playing as a guest."
        : linked
          ? "This guest profile is linked. Sign in with Discord to manage your account."
          : guest
            ? "Your first Discord sign-in keeps this guest profile and its seats."
            : "Sign in with Discord or play as a guest.";
    container.replaceChildren(
      h("summary", {}, "Account"),
      h(
        "div",
        { class: "account-options" },
        signedIn
          ? h(
              "p",
              { class: "discord-profile" },
              discordAvatar
                ? h("img", {
                    class: "discord-avatar",
                    src: discordAvatar,
                    alt: "",
                    width: 32,
                    height: 32,
                    referrerpolicy: "no-referrer",
                    onerror: ({ currentTarget }) => {
                      currentTarget.hidden = true;
                    },
                  })
                : null,
              h("img", {
                src: "/assets/icons/ui/discord.svg",
                alt: "",
                width: 16,
                height: 16,
              }),
              h("bdi", {}, discordUsername ?? "Discord account"),
            )
          : null,
        description ? h("p", {}, description) : null,
        signedIn ? control("Sign out", signOut) : null,
        discord && signedIn
          ? control("Refresh Discord profile", () => authorize("refresh"))
          : null,
        discord && !signedIn
          ? control("Sign in with Discord", () => authorize())
          : null,
      ),
    );
  }

  const ready = (checkSession ? request() : Promise.resolve(null))
    .then((data) => {
      if (!data) return null;
      render(menu, data);
      render(matchMenu, data);
      return data;
    })
    .catch(() => {
      // Account availability is independent of room play.
    });
  return {
    matchMenu,
    matchNotice,
    ready,
    signIn: () => control("Sign in with Discord", () => authorize()),
    signOut: () => control("Sign out", signOut),
  };
}
