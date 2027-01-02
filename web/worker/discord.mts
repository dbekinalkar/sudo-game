import type { AccountProfile, WorkerEnv } from "./env.mts";

type DiscordClient = { clientId: string; secret: string; redirectUri?: string };
type AuthorizationConfig = DiscordClient & { redirectUri: string };
export type ActivityConfig = DiscordClient & { botToken: string; origin: string };

const origin = "https://discord.com";
export const discordProvider = "discord";
export const validActivityInstance = (instance: unknown): instance is string =>
  typeof instance === "string" && /^[\w-]{1,160}$/.test(instance);

export function activityConfiguration(env: WorkerEnv): ActivityConfig | null {
  if (
    env.DISCORD_ACTIVITY_ENABLED !== "true" ||
    !env.DISCORD_CLIENT_ID || !/^\d{17,20}$/.test(env.DISCORD_CLIENT_ID) ||
    !env.DISCORD_CLIENT_SECRET ||
    !env.DISCORD_ACTIVITY_BOT_TOKEN
  )
    return null;
  return {
    clientId: env.DISCORD_CLIENT_ID,
    secret: env.DISCORD_CLIENT_SECRET,
    botToken: env.DISCORD_ACTIVITY_BOT_TOKEN,
    origin: `https://${env.DISCORD_CLIENT_ID}.discordsays.com`,
  };
}

export async function activityIncludes(config: ActivityConfig, instance: string, userId: string) {
  const url = new URL(
    `/api/v10/applications/${config.clientId}/activity-instances/${instance}`,
    origin,
  );
  const response = await fetch(url, {
    headers: { Authorization: `Bot ${config.botToken}` },
    redirect: "error",
    signal: AbortSignal.timeout(8000),
  });
  if (response.status === 404) return false;
  if (response.status === 429) {
    const seconds = Math.ceil(Number(response.headers.get("Retry-After")));
    throw Object.assign(new Error("Discord Activity lookup was rate limited."), {
      retryAfter: Number.isFinite(seconds) && seconds > 0 ? seconds : 60,
    });
  }
  if (!response.ok) throw new Error("Discord Activity lookup failed.");
  const data = await response.json<Record<string, unknown>>();
  return (
    data.application_id === config.clientId &&
    data.instance_id === instance &&
    Array.isArray(data.users) &&
    data.users.includes(userId)
  );
}

export function discordConfiguration(env: WorkerEnv, requestUrl: URL, callbackPath: string): AuthorizationConfig | null {
  if (
    !env.DISCORD_CLIENT_ID || !/^\d{17,20}$/.test(env.DISCORD_CLIENT_ID) ||
    !env.DISCORD_CLIENT_SECRET
  )
    return null;
  let callback;
  try {
    callback = new URL(env.DISCORD_REDIRECT_URI ?? "");
  } catch {
    return null;
  }
  const secure =
    callback.protocol === "https:" ||
    (callback.protocol === "http:" &&
      ["localhost", "127.0.0.1"].includes(callback.hostname));
  if (
    !secure ||
    callback.origin !== requestUrl.origin ||
    callback.href !== callback.origin + callbackPath
  )
    return null;
  return {
    clientId: env.DISCORD_CLIENT_ID,
    secret: env.DISCORD_CLIENT_SECRET,
    redirectUri: callback.href,
  };
}

export function discordAuthorization(config: AuthorizationConfig, state: string, challenge: string) {
  const url = new URL("/oauth2/authorize", origin);
  url.search = new URLSearchParams({
    client_id: config.clientId,
    redirect_uri: config.redirectUri,
    response_type: "code",
    scope: "identify",
    state,
    code_challenge: challenge,
    code_challenge_method: "S256",
  }).toString();
  return url.href;
}

export function discordIssuer(issuer: string | null) {
  return issuer === null || issuer === origin;
}

function defaultAvatar(id: string, discriminator?: unknown) {
  return typeof discriminator === "string" &&
    /^\d{4}$/.test(discriminator) &&
    Number(discriminator)
    ? Number(discriminator) % 5
    : (BigInt(id) >> 22n) % 6n;
}

export function discordAvatarUrl({ id, avatar }: Pick<AccountProfile, "id" | "avatar">, cdn = "https://cdn.discordapp.com", format = "webp") {
  if (avatar && !avatar.startsWith("default:"))
    return `${cdn}/avatars/${id}/${avatar}.${format}?size=64`;
  const index = avatar ? avatar.slice("default:".length) : defaultAvatar(id);
  return `${cdn}/embed/avatars/${index}.png`;
}

export async function exchangeDiscordCode(config: DiscordClient, code: string, verifier?: string) {
  const tokenResponse = await fetch(new URL("/api/v10/oauth2/token", origin), {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({
      client_id: config.clientId,
      client_secret: config.secret,
      grant_type: "authorization_code",
      ...(config.redirectUri ? { redirect_uri: config.redirectUri } : {}),
      ...(verifier ? { code_verifier: verifier } : {}),
      code,
    }),
    redirect: "error",
    signal: AbortSignal.timeout(8000),
  });
  if (!tokenResponse.ok) throw new Error("Discord code exchange failed.");
  const { access_token: token } = await tokenResponse.json<Record<string, unknown>>();
  if (typeof token !== "string" || !token)
    throw new Error("Missing Discord token.");
  return token;
}

export async function discordUser(token: string): Promise<AccountProfile> {
  const userResponse = await fetch(new URL("/api/v10/users/@me", origin), {
    headers: { Authorization: `Bearer ${token}` },
    redirect: "error",
    signal: AbortSignal.timeout(8000),
  });
  if (!userResponse.ok) throw new Error("Discord identity lookup failed.");
  const { id, username, avatar, discriminator } = await userResponse.json<Record<string, unknown>>();
  if (typeof id !== "string" || !/^\d{17,20}$/.test(id))
    throw new Error("Invalid Discord identity.");
  return {
    id,
    avatar:
      typeof avatar === "string" && /^(?:a_)?[a-f0-9]{32}$/.test(avatar)
        ? avatar
        : `default:${defaultAvatar(id, discriminator)}`,
    username:
      typeof username === "string" && username.length <= 64
        ? username.trim()
        : "",
  };
}
