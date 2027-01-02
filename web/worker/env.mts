import type { Accounts } from "./accounts.mts";
import type { Room } from "./room.mts";

export interface WorkerEnv {
  ROOMS: DurableObjectNamespace<Room>;
  ACCOUNTS: DurableObjectNamespace<Accounts>;
  ASSETS: Fetcher;
  ROOM_CREATION_LIMIT: RateLimit;
  GUEST_REQUEST_LIMIT: RateLimit;
  STAGING_DISCORD_ONLY?: string;
  STAGING_DISCORD_IDS?: string;
  LOCAL_GUEST_HOSTS?: string;
  ROOM_TTL_SECONDS?: string;
  ROOM_WEBSOCKETS?: string;
  ACTIVITY_WEBSOCKETS?: string;
  DISCORD_ACTIVITY_ENABLED?: string;
  DISCORD_ACTIVITY_BOT_TOKEN?: string;
  DISCORD_INTERACTIONS_PUBLIC_KEY?: string;
  DISCORD_CLIENT_ID?: string;
  DISCORD_CLIENT_SECRET?: string;
  DISCORD_REDIRECT_URI?: string;
}

export type AccountProfile = {
  id: string;
  username: string | null;
  avatar: string | null;
};

export interface AuthAttempt {
  mode: "signin" | "link" | "refresh";
  guest: string | null;
  verifier: string;
  returnTo: string;
  tokenHash?: string | null;
}
