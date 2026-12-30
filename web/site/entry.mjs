import { activityClientId } from "./api.mjs";
import { hasLaunch, openActivity } from "./activity.mjs";
import { mountActivityStatus } from "./react/site-routes.mjs";

async function launch() {
  if (!activityClientId) {
    await import("./game.mjs");
    return;
  }

  const app = document.getElementById("app");
  const nav = document.querySelector(".site-nav");
  nav.hidden = true;
  app.className = "desk";
  const status = mountActivityStatus(app);
  status.show();
  try {
    await openActivity();
  } catch (error) {
    status.show(error.message ?? "Discord sign-in failed. Try reopening SUDO.", hasLaunch);
    return;
  }
  status.unmount();
  nav.hidden = false;
  await import("./game.mjs");
}

await launch();
