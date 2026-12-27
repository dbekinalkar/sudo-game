import { accountLifetime, attemptLifetime } from "./accounts.mjs";
import {
  discordAuthorization,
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
  [`${prefix}/discord/unlink`, "POST"],
]);

export function authRoute(path) {
  return routes.get(path);
}

export function isDiscordCallback(path) {
  return path === callbackPath;
}

export async function accountRequest(request, env, url, body) {
  const config = discordConfiguration(env, url, callbackPath);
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
    return Response.json(
      {
        discord: Boolean(config),
        signedIn: Boolean(subject),
        discordId: profile?.id ?? null,
        discordUsername: profile?.username ?? null,
        guest: Boolean(guest),
        linked,
        canUnlink: Boolean(subject && (!guest || guest === subject)),
      },
      { headers },
    );
  }
  if (url.pathname === `${prefix}/signout`) {
    if (tokenHash) await accounts.signOut(tokenHash);
    headers.append("Set-Cookie", cookie(url, accountCookie, "", 0));
    return new Response(null, { status: 204, headers });
  }
  if (url.pathname === `${prefix}/discord/unlink`) {
    if (!subject)
      return failure("Sign in with Discord to unlink your account.", 401);
    const player = await accounts.unlink(discordProvider, tokenHash, guest);
    if (player === "conflict")
      return failure(
        "Unlink from the browser that linked this account or from a fresh browser.",
        409,
      );
    if (!player)
      return failure("Sign in with Discord to unlink your account.", 401);
    headers.append("Set-Cookie", cookie(url, accountCookie, "", 0));
    headers.append("Set-Cookie", issueGuest(url, player));
    return new Response(null, { status: 204, headers });
  }
  if (url.pathname === callbackPath) {
    const state = url.searchParams.get("state");
    if (!config || !state || state !== readCookie(request, attemptCookie, 64))
      return result(url, "expired");
    const attempt = await accounts.consume(state, guest);
    if (!attempt || subject) return result(url, "expired");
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
    const token = secretToken();
    const outcome = await accounts.complete(
      discordProvider,
      profile.id,
      attempt.mode,
      guest,
      await digest(token),
      profile.username,
    );
    return result(
      url,
      outcome,
      attempt.returnTo,
      ["linked", "signed-in"].includes(outcome) ? token : undefined,
    );
  }
  if (!config) return failure("Discord sign-in is unavailable here.", 503);
  const { mode, returnTo } = body;
  if (
    !["link", "signin"].includes(mode) ||
    typeof returnTo !== "string" ||
    !/^(?:\/|\/my-rooms|\/lobbies|\/rooms\/[a-f0-9]{32})$/.test(returnTo)
  )
    return failure("Invalid Discord sign-in request.", 400);
  if (subject) return failure("Sign out of Discord before continuing.", 409);
  if (mode === "link" && !guest)
    return failure("Create or join a room as a guest first.", 403);
  const state = secretToken();
  const verifier = secretToken();
  await accounts.begin(state, { mode, guest, returnTo, verifier });
  headers.append(
    "Set-Cookie",
    cookie(url, attemptCookie, state, attemptLifetime / 1000, callbackPath),
  );
  return Response.json(
    { authorize: discordAuthorization(config, state, await digest(verifier)) },
    { headers },
  );
}
