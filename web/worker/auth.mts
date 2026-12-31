import { accountLifetime, attemptLifetime } from "./accounts.mts";
import type { ActivityConfig } from "./discord.mts";
import type { WorkerEnv } from "./env.mts";
import {
  activityIncludes,
  discordAuthorization,
  discordAvatarUrl,
  discordConfiguration,
  discordIssuer,
  discordProvider,
  discordUser,
  exchangeDiscordCode,
  validActivityInstance,
} from "./discord.mts";

const prefix = "/api/v1/auth";
const callbackPath = `${prefix}/discord/callback`;
const activityPath = `${prefix}/discord/activity`;
const guestCookie = "sudo_guest";
const accountCookie = "sudo_account";
const activityCookie = "sudo_activity";
const attemptCookie = "sudo_discord_state";
const stageHint = "sudo_stage";
const guestSeconds = 7 * 24 * 60 * 60;
const encoder = new TextEncoder();

export function failure(error: string, status: number, headers: Record<string, string> = {}) {
  return Response.json(
    { error },
    { status, headers: { "Cache-Control": "no-store", ...headers } },
  );
}

export function randomId() {
  return crypto.randomUUID().replaceAll("-", "");
}

export function stagingAllows(env: WorkerEnv, discordId?: string | null) {
  if (env.STAGING_DISCORD_ONLY !== "true") return true;
  return Boolean(
    discordId &&
    typeof env.STAGING_DISCORD_IDS === "string" &&
    env.STAGING_DISCORD_IDS.split(/[\s,]+/).includes(discordId),
  );
}

export async function requireActivityMembership(config: ActivityConfig, instance: string, discordId?: string | null) {
  try {
    if (discordId && (await activityIncludes(config, instance, discordId)))
      return null;
    return failure("Join this SUDO Activity in Discord to continue.", 403);
  } catch (error) {
    if (error instanceof Error && "retryAfter" in error && error.retryAfter) {
      return failure("Discord is busy. Try again shortly.", 429, {
        "Retry-After": String(error.retryAfter),
      });
    }
    return failure("Discord Activity membership could not be verified. Try again.", 503);
  }
}

export function canCreateRoom(env: WorkerEnv, url: URL, subject?: string | null) {
  // Allow guest hosts on the loopback development server.
  return Boolean(
    subject ||
    (env.LOCAL_GUEST_HOSTS === "true" &&
      env.STAGING_DISCORD_ONLY !== "true" &&
      url.protocol === "http:" &&
      ["127.0.0.1", "localhost", "[::1]"].includes(url.hostname)),
  );
}

function secretToken() {
  return randomId() + randomId();
}

function readCookie(request: Request, name: string, length: number) {
  return (
    request.headers
      .get("Cookie")
      ?.match(
        new RegExp(`(?:^|;\\s*)${name}=([a-f0-9]{${length}})(?:;|$)`),
      )?.[1] ?? null
  );
}

function cookie(url: URL, name: string, value: string, seconds: number, path = "/") {
  const secure = url.protocol === "https:" ? "; Secure" : "";
  return `${name}=${value}; Path=${path}; HttpOnly; SameSite=Lax; Max-Age=${seconds}${secure}`;
}

function activitySession(config: ActivityConfig, value: string, seconds: number) {
  return `${activityCookie}=${value}; Domain=${new URL(config.origin).hostname}; Path=/; HttpOnly; Secure; SameSite=None; Partitioned; Max-Age=${seconds}`;
}

export function issueGuest(url: URL, guest: string) {
  return cookie(url, guestCookie, guest, guestSeconds);
}

// UI hint only. Every staging room request verifies the HttpOnly account cookie.
function browserStageHint(url: URL, seconds: number) {
  return cookie(url, stageHint, seconds ? "1" : "", seconds).replace(
    "; HttpOnly",
    "",
  );
}

async function digest(value: string) {
  const bytes = new Uint8Array(
    await crypto.subtle.digest("SHA-256", encoder.encode(value)),
  );
  return btoa(String.fromCharCode(...bytes))
    .replaceAll("+", "-")
    .replaceAll("/", "_")
    .replace(/=+$/, "");
}

// Room membership has one stable subject, with either a legacy guest cookie
// or a separately revocable application session as its credential.
export async function resolvePlayer(request: Request, env: WorkerEnv, activity: ActivityConfig | null) {
  const guest = activity ? null : readCookie(request, guestCookie, 32);
  const token = readCookie(
    request,
    activity ? activityCookie : accountCookie,
    64,
  );
  const tokenHash = token ? await digest(token) : null;
  const session = tokenHash
    ? await env.ACCOUNTS.getByName("accounts").session(tokenHash)
    : null;
  const subject = session?.subject ?? null;
  return { guest, tokenHash, subject, player: subject ?? guest, expires: session?.expires };
}

function result(url: URL, outcome: string, returnTo = "/", token?: string) {
  const destination = new URL(returnTo, url.origin);
  destination.searchParams.set("discord", outcome);
  const headers = new Headers({
    Location: destination.pathname + destination.search,
    "Cache-Control": "no-store",
    "Referrer-Policy": "no-referrer",
  });
  headers.append("Set-Cookie", cookie(url, attemptCookie, "", 0, callbackPath));
  if (token)
    headers.append(
      "Set-Cookie",
      cookie(url, accountCookie, token, accountLifetime / 1000),
    );
  return new Response(null, { status: 303, headers });
}

const routes = new Map([
  [callbackPath, "GET"],
  [prefix, "GET"],
  [`${prefix}/discord/start`, "POST"],
  [activityPath, "POST"],
  [`${prefix}/signout`, "POST"],
]);

export function authRoute(path: string) {
  return routes.get(path);
}

export function isDiscordCallback(path: string) {
  return path === callbackPath;
}

export async function accountRequest(request: Request, env: WorkerEnv, url: URL, body: Record<string, unknown>, activity: ActivityConfig | null) {
  const config = activity ? null : discordConfiguration(env, url, callbackPath);
  const staging = env.STAGING_DISCORD_ONLY === "true";
  const { guest, tokenHash, subject } = await resolvePlayer(
    request,
    env,
    activity,
  );
  const accounts = env.ACCOUNTS.getByName("accounts");
  const headers = new Headers({ "Cache-Control": "no-store" });
  if (url.pathname === prefix) {
    const profile = subject
      ? await accounts.profile(discordProvider, subject)
      : null;
    const linked = Boolean(
      profile ||
      (config && guest && (await accounts.linked(discordProvider, guest))),
    );
    const stagingAllowed = stagingAllows(env, profile?.id);
    return Response.json(
      {
        discord: Boolean(config),
        signedIn: Boolean(subject),
        canCreateRoom: stagingAllowed && canCreateRoom(env, url, subject),
        stagingAllowed,
        discordId: profile?.id ?? null,
        discordUsername: profile?.username ?? null,
        discordAvatar: profile
          ? discordAvatarUrl(profile, activity ? "/discord-cdn" : undefined)
          : null,
        guest: Boolean(guest),
        linked,
      },
      { headers },
    );
  }
  if (url.pathname === `${prefix}/signout`) {
    if (tokenHash) await accounts.signOut(tokenHash);
    headers.append(
      "Set-Cookie",
      activity
        ? activitySession(activity, "", 0)
        : cookie(url, accountCookie, "", 0),
    );
    if (staging && !activity)
      headers.append("Set-Cookie", browserStageHint(url, 0));
    return new Response(null, { status: 204, headers });
  }
  if (url.pathname === activityPath) {
    if (!activity) return failure("Discord Activity sign-in is unavailable.", 404);
    const { code, instance } = body;
    if (
      typeof code !== "string" ||
      !code ||
      code.length > 512 ||
      !validActivityInstance(instance)
    )
      return failure("Invalid Discord Activity sign-in request.", 400);
    let accessToken, profile;
    try {
      accessToken = await exchangeDiscordCode(activity, code);
      profile = await discordUser(accessToken);
    } catch {
      return failure("Discord Activity sign-in failed. Try opening SUDO again.", 401);
    }
    if (!stagingAllows(env, profile.id))
      return failure("This Discord account is not on the staging allowlist.", 403);
    const denied = await requireActivityMembership(activity, instance, profile.id);
    if (denied) return denied;
    const token = secretToken();
    await accounts.complete(
      discordProvider,
      profile.id,
      "signin",
      null,
      await digest(token),
      profile.username,
      profile.avatar,
    );
    if (tokenHash) await accounts.signOut(tokenHash);
    headers.append(
      "Set-Cookie",
      activitySession(activity, token, accountLifetime / 1000),
    );
    const sharedRoom = await accounts.activityRoom(activity.clientId, instance);
    return Response.json(
      { accessToken, room: sharedRoom?.room ?? null },
      { headers },
    );
  }
  if (url.pathname === callbackPath) {
    const state = url.searchParams.get("state");
    if (!config || !state || state !== readCookie(request, attemptCookie, 64))
      return result(url, "expired");
    const attempt = await accounts.consume(state, guest);
    if (
      !attempt ||
      (attempt.mode === "refresh"
        ? !subject || attempt.tokenHash !== tokenHash
        : subject)
    )
      return result(url, "expired", attempt?.returnTo);
    if (!discordIssuer(url.searchParams.get("iss")))
      return result(url, "failed", attempt.returnTo);
    if (url.searchParams.get("error") === "access_denied")
      return result(url, "cancelled", attempt.returnTo);
    const code = url.searchParams.get("code");
    if (!code || code.length > 512 || url.searchParams.has("error"))
      return result(url, "failed", attempt.returnTo);
    let profile;
    try {
      profile = await discordUser(
        await exchangeDiscordCode(config, code, attempt.verifier),
      );
    } catch {
      return result(url, "failed", attempt.returnTo);
    }
    if (!stagingAllows(env, profile.id))
      return result(url, "not-allowed", attempt.returnTo);
    if (attempt.mode === "refresh")
      return result(
        url,
        await accounts.refreshProfile(discordProvider, tokenHash, profile),
        attempt.returnTo,
      );
    const token = secretToken();
    const outcome = await accounts.complete(
      discordProvider,
      profile.id,
      attempt.mode,
      guest,
      await digest(token),
      profile.username,
      profile.avatar,
    );
    const response = result(
      url,
      outcome,
      attempt.returnTo,
      ["linked", "signed-in"].includes(outcome) ? token : undefined,
    );
    if (staging && ["linked", "signed-in"].includes(outcome)) {
      response.headers.append(
        "Set-Cookie",
        browserStageHint(url, accountLifetime / 1000),
      );
    }
    return response;
  }
  if (!config) return failure("Discord sign-in is unavailable here.", 503);
  const { mode, returnTo } = body;
  if (
    (mode !== "link" && mode !== "signin" && mode !== "refresh") ||
    typeof returnTo !== "string" ||
    !/^(?:\/|\/my-rooms|\/lobbies|\/rooms\/[a-f0-9]{32})$/.test(returnTo)
  )
    return failure("Invalid Discord sign-in request.", 400);
  if (mode === "refresh" && !subject)
    return failure("Sign in with Discord to refresh your profile.", 401);
  if (subject) {
    if (!stagingAllows(env, await accounts.linked(discordProvider, subject)))
      return failure(
        "This Discord account is not on the staging allowlist.",
        403,
      );
    if (mode !== "refresh") {
      if (!staging)
        return failure("Sign out of Discord before continuing.", 409);
      headers.append(
        "Set-Cookie",
        browserStageHint(url, accountLifetime / 1000),
      );
      return Response.json({ resume: true }, { headers });
    }
  }
  if (mode === "link" && !guest)
    return failure("Create or join a room as a guest first.", 403);
  const state = secretToken();
  const verifier = secretToken();
  await accounts.begin(state, {
    mode,
    guest,
    returnTo,
    verifier,
    ...(mode === "refresh" ? { tokenHash } : {}),
  });
  headers.append(
    "Set-Cookie",
    cookie(url, attemptCookie, state, attemptLifetime / 1000, callbackPath),
  );
  return Response.json(
    { authorize: discordAuthorization(config, state, await digest(verifier)) },
    { headers },
  );
}
