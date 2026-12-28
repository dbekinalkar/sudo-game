import { activityClientId } from "./api.mjs";
import { hasLaunch, openActivity } from "./activity.mjs";
import { button, element as h } from "./ui.mjs";

if (activityClientId) {
  const app = document.getElementById("app");
  const nav = document.querySelector(".site-nav");
  nav.hidden = true;
  app.className = "desk";
  app.replaceChildren(
    h(
      "section",
      { class: "directory-page" },
      h("p", { role: "status" }, "Connecting to Discord…"),
    ),
  );
  try {
    await openActivity();
    app.replaceChildren();
    nav.hidden = false;
    await import("./game.mjs");
  } catch (error) {
    app.replaceChildren(
      h(
        "section",
        { class: "directory-page" },
        h("h1", {}, "SUDO in Discord"),
        h("p", {}, error.message ?? "Discord sign-in failed. Try reopening SUDO."),
        hasLaunch ? button("Try again", () => location.reload()) : null,
      ),
    );
  }
} else {
  await import("./game.mjs");
}
