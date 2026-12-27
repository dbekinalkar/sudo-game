import { button, element as h } from "./ui.mjs";
import { requestApi } from "./api.mjs";

const endpoint = "/api/v1/auth";
const outcomes = new Map([
  ["linked", "Discord linked. Your seat stays yours."],
  ["signed-in", "Signed in with Discord."],
  [
    "conflict",
    "This Discord account or guest profile is already linked elsewhere. Your current seat is unchanged.",
  ],
  ["expired", "Discord authorization expired. Please try again."],
  ["cancelled", "Discord authorization cancelled."],
  ["failed", "Discord authorization failed. Please try again."],
]);

export function createAccountControls(room, message) {
  const page = location.pathname.replace(/\/$/, "");
  const returnTo = room
    ? `/rooms/${room}`
    : ["/my-rooms", "/lobbies"].includes(page)
      ? page
      : "/";
  const menu = h("details", { class: "account-menu", hidden: true });
  const matchMenu = h("details", { class: "account-menu", hidden: true });
  const tools = document.querySelector(".site-tools");
  tools.append(menu);
  const url = new URL(location.href);
  if (url.searchParams.has("discord")) {
    const text = outcomes.get(url.searchParams.get("discord"));
    url.searchParams.delete("discord");
    history.replaceState(history.state, "", url);
    if (text) {
      const notice = h("details", { class: "account-notice", open: true });
      notice.append(
        h("summary", {}, "Notification"),
        h(
          "div",
          { class: "notice-options" },
          h("p", { role: "status" }, text),
          button(
            "Dismiss",
            () => {
              notice.remove();
              (
                document.querySelector(".match-app [aria-selected=true]") ??
                menu.querySelector("summary")
              )?.focus();
            },
            { class: "quiet-button" },
          ),
        ),
      );
      tools.prepend(notice);
    }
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

  async function authorize() {
    const { authorize: url } = await request("/discord/start", {
      mode: "signin",
      returnTo,
    });
    location.assign(url);
  }

  function endSession(path, ask) {
    return async () => {
      if (
        ask &&
        !window.confirm(
          "Unlink Discord and sign out on all devices? This browser will keep guest access to your active rooms.",
        )
      )
        return;
      await request(path, {});
      location.replace(returnTo);
    };
  }

  function render(
    container,
    { discord, signedIn, guest, linked, canUnlink, discordUsername },
  ) {
    container.hidden = false;
    const description = signedIn
      ? canUnlink
        ? discordUsername
          ? ""
          : "Sign out and back in to show your Discord username."
        : "To unlink, use your original guest browser or sign in from a fresh browser."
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
        signedIn ? control("Sign out", endSession("/signout", false)) : null,
        signedIn && canUnlink
          ? control("Unlink Discord", endSession("/discord/unlink", true))
          : null,
        discord && !signedIn
          ? control("Sign in with Discord", authorize)
          : null,
      ),
    );
  }

  const ready = request()
    .then((data) => {
      render(menu, data);
      render(matchMenu, data);
      return data;
    })
    .catch(() => {
      // Account availability is independent of room play.
    });
  return { matchMenu, ready };
}
