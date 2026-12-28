import { activityClientId, requestApi } from "./api.mjs";
import { button, element as h } from "./ui.mjs";

const launch = new URLSearchParams(location.search);
const hasLaunch = launch.has("frame_id") && launch.has("instance_id");

async function openActivity() {
  if (window.parent === window)
    throw new Error("Open SUDO from Discord’s App Launcher.");
  if (!hasLaunch) {
    const { data } = await requestApi("/api/v1/auth");
    if (data.signedIn && data.stagingAllowed) return;
    throw new Error("Relaunch SUDO from Discord to sign in.");
  }
  const { DiscordSDK } = await import("./discord-sdk.mjs");
  const sdk = new DiscordSDK(activityClientId, {
    disableConsoleLogOverride: true,
  });
  let timer;
  try {
    await Promise.race([
      sdk.ready(),
      new Promise((_, reject) => {
        timer = setTimeout(
          () => reject(new Error("Discord didn’t connect. Try reopening SUDO.")),
          8000,
        );
      }),
    ]);
  } finally {
    clearTimeout(timer);
  }
  const { code } = await sdk.commands
    .authorize({
      client_id: activityClientId,
      response_type: "code",
      prompt: "none",
      scope: ["identify"],
    })
    .catch(() => {
      throw new Error("Discord sign-in was cancelled or unavailable.");
    });
  const { data } = await requestApi("/api/v1/auth/discord/activity", {
    code,
    instance: sdk.instanceId,
  });
  let authenticated = false;
  try {
    authenticated = Boolean(
      await sdk.commands.authenticate({ access_token: data.accessToken }),
    );
  } finally {
    if (!authenticated)
      await requestApi("/api/v1/auth/signout", {}).catch(() => {});
  }
  if (!authenticated) throw new Error("Discord couldn’t finish signing in.");
  const { data: session } = await requestApi("/api/v1/auth");
  if (!session.signedIn)
    throw new Error("SUDO couldn’t keep your session in this Discord client.");
  history.replaceState(history.state, "", location.pathname);
}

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
