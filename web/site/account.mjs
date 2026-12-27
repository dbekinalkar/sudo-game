import { button, element as h } from "./ui.mjs";
import { requestApi } from "./api.mjs";

const endpoint = "/api/v1/auth";
const outcomes = new Map([
  ["linked", "Discord linked. Your seat stays yours."],
  [
    "signed-in",
    "Signed in with Discord. Open your room invite to resume your seat.",
  ],
  [
    "unlinked",
    "This Discord account has no linked guest profile. Play as a guest, then link Discord.",
  ],
  [
    "conflict",
    "This Discord account or guest profile is already linked elsewhere. Your current seat is unchanged.",
  ],
  ["expired", "Discord authorization expired. Please try again."],
  ["cancelled", "Discord authorization cancelled."],
  ["failed", "Discord authorization failed. Please try again."],
]);

export function createAccountControls(room, message) {
  const returnTo = room ? `/rooms/${room}` : "/";
  const menu = h("details", { class: "account-menu", hidden: true });
  const matchMenu = h("details", { class: "account-menu", hidden: true });
  document.querySelector(".masthead").append(menu);
  const url = new URL(location.href);
  if (url.searchParams.has("discord")) {
    message(outcomes.get(url.searchParams.get("discord")) ?? "");
    url.searchParams.delete("discord");
    history.replaceState(history.state, "", url);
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

  function authorize(mode) {
    return async () => {
      const { authorize: url } = await request("/discord/start", {
        mode,
        returnTo,
      });
      location.assign(url);
    };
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

  function render(container, { discord, signedIn, guest, linked, canUnlink }) {
    container.hidden = !discord && !signedIn;
    if (container.hidden) return;
    const description = signedIn
      ? canUnlink
        ? "Discord is linked. Keep your invite to resume your seat on another device."
        : "To unlink, use your original guest browser or sign in from a fresh browser."
      : linked
        ? "This guest profile is linked. Sign in with Discord to manage your account."
        : guest
          ? "Link Discord to keep access to this guest profile on another device."
          : "Create or join a room as a guest, or sign in to recover a linked seat.";
    container.replaceChildren(
      h("summary", {}, "Account"),
      h(
        "div",
        { class: "account-options" },
        h("p", {}, description),
        signedIn ? control("Sign out", endSession("/signout", false)) : null,
        signedIn && canUnlink
          ? control("Unlink Discord", endSession("/discord/unlink", true))
          : null,
        !signedIn && guest && !linked
          ? control("Link Discord", authorize("link"))
          : null,
        !signedIn ? control("Sign in with Discord", authorize("signin")) : null,
      ),
    );
  }

  void request()
    .then((data) => {
      render(menu, data);
      render(matchMenu, data);
    })
    .catch(() => {
      // Account availability is independent of room play.
    });
  return matchMenu;
}
