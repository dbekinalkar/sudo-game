import { QueryClient } from "@tanstack/query-core";
import { lobbySchema, matchSchema } from "./protocol";
import type { Lobby, MatchProjection } from "./protocol";
export {
  checkRequest,
  checkResponse,
  errorSchema,
  savedSetupDraftSchema,
} from "./protocol";
export { createRoomEvents } from "./room-events";

type Read = (path: string) => Promise<{ data: unknown }>;
type CachedRoom = Lobby | MatchProjection;

export function createRoomData(room: string, read: Read) {
  const cache = new QueryClient({
    defaultOptions: {
      queries: {
        retry: false,
        staleTime: 0,
        gcTime: 60_000,
        networkMode: "always",
      },
    },
  });
  let viewer = "guest";

  const load = <T extends CachedRoom>(
    key: "lobby" | "view",
    request: () => Promise<T>,
  ) => {
    const queryKey = ["room", room, viewer, key] as const;
    return cache.fetchQuery({
      queryKey,
      queryFn: async () => {
        const next = await request();
        const previous = cache.getQueryData<T>(queryKey);
        return previous &&
          previous.seat === next.seat &&
          previous.revision > next.revision
          ? previous
          : next;
      },
    });
  };

  return {
    lobby(remember = false) {
      return load("lobby", async () =>
        lobbySchema.parse(
          (await read(remember ? "/lobby?remember=1" : "/lobby")).data,
        ),
      );
    },
    view() {
      return load("view", async () =>
        matchSchema.parse((await read("/view")).data),
      );
    },
    updateIdentity(id: string | null) {
      const key = id ?? "guest";
      if (key === viewer) return;
      viewer = key;
      cache.clear();
    },
    clear() {
      cache.clear();
    },
  };
}

export {
  isProbePayment,
  reconcileDraft,
  reduceNavigation,
  reducePrefix,
  reduceSubmission,
} from "./match-state";
