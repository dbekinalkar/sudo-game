import { z } from "zod";

const scope = z.enum(["lobby", "match"]);
const frame = z.discriminatedUnion("type", [
  z.strictObject({
    v: z.literal(1),
    type: z.literal("ready"),
    scope,
    seat: z.int().min(0).max(4),
    leaseMs: z.int().positive().max(600_000),
  }),
  z.strictObject({
    v: z.literal(1),
    type: z.literal("changed"),
    scope,
    revision: z.int().nonnegative(),
  }),
]);

export type RoomChange = Extract<z.infer<typeof frame>, { type: "changed" }>;

export function createRoomEvents(
  path: string,
  refresh: (change?: RoomChange) => void,
  retryAt: () => number,
) {
  let seat: number | null = null;
  let socket: WebSocket | null = null;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let failures = 0;
  let connected = false;

  function close() {
    const previous = socket;
    socket = null;
    connected = false;
    clearTimeout(timer);
    previous?.close();
  }

  function schedule(delay: number) {
    timer = setTimeout(connect, Math.max(delay, retryAt() - Date.now()));
  }

  function connect() {
    if (seat === null) return;
    if (retryAt() > Date.now()) {
      schedule(0);
      return;
    }

    const url = new URL(path, location.href);
    url.protocol = location.protocol === "https:" ? "wss:" : "ws:";
    const next = new WebSocket(url);
    socket = next;

    function disconnect(renew = false) {
      if (socket !== next) return;
      close();
      const backoff = renew ? 0 : Math.min(60_000, 1_000 * 2 ** failures++);
      schedule(backoff * (0.5 + Math.random() * 0.5));
      refresh();
    }

    timer = setTimeout(disconnect, 8_000);
    next.addEventListener("close", () => disconnect());
    next.addEventListener("message", ({ data }) => {
      if (socket !== next || typeof data !== "string" || data.length > 256)
        return;
      let value: unknown;
      try {
        value = JSON.parse(data);
      } catch {
        disconnect();
        return;
      }
      const message = frame.safeParse(value);
      if (!message.success) {
        disconnect();
        return;
      }
      const event = message.data;
      if (event.type === "ready") {
        if (connected || event.seat !== seat) {
          disconnect();
          return;
        }
        connected = true;
        failures = 0;
        clearTimeout(timer);
        timer = setTimeout(() => disconnect(true), event.leaseMs);
        refresh();
      } else if (connected) {
        refresh(event);
      }
    });
  }

  return {
    get connected() {
      return connected;
    },
    follow(nextSeat: number | null) {
      if (seat === nextSeat) return;
      close();
      seat = nextSeat;
      failures = 0;
      if (seat !== null && typeof WebSocket !== "undefined") schedule(0);
    },
  };
}
