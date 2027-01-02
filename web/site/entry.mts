import { activityClientId } from "./api.mts";
import { hasLaunch, openActivity } from "./activity.mts";
import { mountActivityStatus } from "./react/site-routes.mjs";

async function launch() {
  if (!activityClientId) {
    await import("./game.mjs");
    return;
  }

  document.documentElement.dataset.discordActivity = "";
  const app = document.getElementById("app");
  const nav = document.querySelector<HTMLElement>(".site-nav");
  if (!nav || !app) throw new Error("The application page is incomplete.");
  nav.hidden = true;
  app.className = "desk";
  const status = mountActivityStatus(app);
  status.show();
  try {
    await openActivity();
  } catch (error) {
    status.show(error instanceof Error ? error.message : "Discord sign-in failed. Try reopening SUDO.", hasLaunch);
    return;
  }
  status.unmount();
  nav.hidden = false;
  await import("./game.mjs");
}

await launch();
