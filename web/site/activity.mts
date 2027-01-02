import { activityClientId, requestApi } from "./api.mts";
import { activitySdk } from "./activity-build.mjs";
import type { DiscordSDK as EmbeddedSdk } from "../activity/sdk.mts";
import type * as EmbeddedSdkModule from "../activity/sdk.mts";
import type { Account } from "../client/protocol.ts";

const launch = new URLSearchParams(location.search);
export const hasLaunch = launch.has("frame_id") && launch.has("instance_id");
const launchKeys = [
  "frame_id",
  "instance_id",
  "platform",
  "guild_id",
  "channel_id",
  "location_id",
  "mobile_app_version",
];

let sdk: EmbeddedSdk | undefined;
let sharedRoom: string | null;

export function activityHref(path: string) {
  if (!activityClientId || !hasLaunch) return path;
  const url = new URL(path, location.origin);
  for (const key of launchKeys) {
    const value = launch.get(key);
    if (value !== null) url.searchParams.set(key, value);
  }
  return url.pathname + url.search + url.hash;
}

export async function openSharedRoom() {
  if (!sdk) throw new Error("Relaunch SUDO from Discord to sign in.");
  const { data } = await requestApi<{ room: string }>("/api/v1/activity/room", {
    instance: sdk.instanceId,
  });
  sharedRoom = data.room;
  return activityHref(`/rooms/${sharedRoom}`);
}

export function canInviteToActivity(room: string) {
  return Boolean(sdk && sharedRoom === room);
}

export function openDiscordInvite() {
  if (!sdk) throw new Error("Relaunch SUDO from Discord to sign in.");
  return sdk.commands.openInviteDialog();
}

export async function openActivity() {
  if (window.parent === window)
    throw new Error("Open SUDO from Discord’s App Launcher.");
  const compactFrame = matchMedia("(max-width: 480px) and (max-height: 280px)");
  const updateFallback = () => {
    document.documentElement.toggleAttribute("data-discord-collapsed", compactFrame.matches);
  };
  updateFallback();
  compactFrame.addEventListener("change", updateFallback);
  if (!hasLaunch) {
    const { data } = await requestApi<Account>("/api/v1/auth");
    if (data.signedIn && data.stagingAllowed) return;
    throw new Error("Relaunch SUDO from Discord to sign in.");
  }
  if (!activityClientId) throw new Error("Open SUDO from Discord’s App Launcher.");
  const { DiscordSDK, layoutModeEvent, layoutModes }: typeof EmbeddedSdkModule =
    await import("./" + activitySdk);
  sdk = new DiscordSDK(activityClientId, {
    disableConsoleLogOverride: true,
  });
  let timer: ReturnType<typeof setTimeout> | undefined;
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
  const { data } = await requestApi<{ accessToken: string; room: string | null }>("/api/v1/auth/discord/activity", {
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
  void sdk.subscribe(layoutModeEvent, ({ layout_mode }) => {
    if (layout_mode === layoutModes.UNHANDLED) {
      compactFrame.addEventListener("change", updateFallback);
      updateFallback();
      return;
    }
    compactFrame.removeEventListener("change", updateFallback);
    document.documentElement.toggleAttribute("data-discord-collapsed", layout_mode === layoutModes.PIP);
  }).catch(() => {
    // Older clients can keep using the compact iframe dimensions.
  });
  const { data: session } = await requestApi<Account>("/api/v1/auth");
  if (!session.signedIn)
    throw new Error("SUDO couldn’t keep your session in this Discord client.");
  sharedRoom = data.room;
  if (
    location.pathname === "/" ||
    (sharedRoom && location.pathname === `/rooms/${sharedRoom}`)
  )
    history.replaceState(history.state, "", await openSharedRoom());
}
