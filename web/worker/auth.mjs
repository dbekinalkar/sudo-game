import { accountLifetime, attemptLifetime } from "./accounts.mjs";
import {
  discordAuthorization,
  discordAvatarUrl,
  discordConfiguration,
  discordIssuer,
  discordProvider,
  discordUser,
  exchangeDiscordCode,
} from "./discord.mjs";

const prefix = "/api/v1/auth";
const callbackPath = `${prefix}/discord/callback`;
const guestCookie = "sudo_guest";
const accountCookie = "sudo_account";
const attemptCookie = "sudo_discord_state";
const stageHint = "sudo_stage";
const guestSeconds = 7 * 24 * 60 * 60;
const encoder = new TextEncoder();

export function failure(error, status, headers = {}) {
  return Response.json(
    { error },
    { status, headers: { "Cache-Control": "no-store", ...headers } },
  );
}

export function randomId() {
  return crypto.randomUUID().replaceAll("-", "");
}

export function stagingAllows(env, discordId) {
  if (env.STAGING_DISCORD_ONLY !== "true") return true;
  return Boolean(
    discordId &&
    typeof env.STAGING_DISCORD_IDS === "string" &&
    env.STAGING_DISCORD_IDS.split(/[\s,]+/).includes(discordId),
  );
}

export function canCreateRoom(env, url, subject) {
  // Local integration fixtures exercise guest play without live Discord credentials.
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

function readCookie(request, name, length) {
  return (
    request.headers
      .get("Cookie")
      ?.match(
        new RegExp(`(?:^|;\\s*)${name}=([a-f0-9]{${length}})(?:;|$)`),
      )?.[1] ?? null
  );
}

function cookie(url, name, value, seconds, path = "/") {
  const secure = url.protocol === "https:" ? "; Secure" : "";
  return `${name}=${value}; Path=${path}; HttpOnly; SameSite=Lax; Max-Age=${seconds}${secure}`;
}

export function issueGuest(url, guest) {
  return cookie(url, guestCookie, guest, guestSeconds);
}

// UI hint only. Every staging room request verifies the HttpOnly account cookie.
function browserStageHint(url, seconds) {
  return cookie(url, stageHint, seconds ? "1" : "", seconds).replace(
    "; HttpOnly",
    "",
  );
}

async function digest(value) {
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
export async function resolvePlayer(request, env) {
  const guest = readCookie(request, guestCookie, 32);
  const token = readCookie(request, accountCookie, 64);
  const tokenHash = token ? await digest(token) : null;
  const subject = tokenHash
    ? await env.ACCOUNTS.getByName("accounts").resolve(tokenHash)
    : null;
  return { guest, tokenHash, subject, player: subject ?? guest };
}

function result(url, outcome, returnTo = "/", token) {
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
  [`${prefix}/signout`, "POST"],
]);

export function authRoute(path) {
  return routes.get(path);
}

export function isDiscordCallback(path) {
  return path === callbackPath;
}

export async function accountRequest(request, env, url, body) {
  const config = discordConfiguration(env, url, callbackPath);
  const staging = env.STAGING_DISCORD_ONLY === "true";
  const { guest, tokenHash, subject } = await resolvePlayer(request, env);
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
        discordAvatar: profile ? discordAvatarUrl(profile) : null,
        guest: Boolean(guest),
        linked,
      },
      { headers },
    );
  }
  if (url.pathname === `${prefix}/signout`) {
    if (tokenHash) await accounts.signOut(tokenHash);
    headers.append("Set-Cookie", cookie(url, accountCookie, "", 0));
    if (staging) headers.append("Set-Cookie", browserStageHint(url, 0));
    return new Response(null, { status: 204, headers });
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
    !["link", "signin", "refresh"].includes(mode) ||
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
