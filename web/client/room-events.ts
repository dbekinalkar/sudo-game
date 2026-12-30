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
  interrupted: (code?: number) => void,
  retryAt: () => number,
) {
  let seat: number | "unknown" | null = null;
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
    clearTimeout(timer);
    timer = setTimeout(connect, Math.max(delay, retryAt() - Date.now()));
  }

  function reconnect(code?: number) {
    close();
    const renew = code === 4001;
    // A dead HTTP snapshot can follow a successful upgrade. Reset the
    // backoff only after an authorized snapshot has been reconciled.
    const backoff = renew ? 0 : Math.min(60_000, 1_000 * 2 ** failures++);
    schedule(backoff * (0.5 + Math.random() * 0.5));
    interrupted(code);
  }

  function connect() {
    if (seat === null || !navigator.onLine) return;
    if (retryAt() > Date.now()) {
      schedule(0);
      return;
    }

    const url = new URL(path, location.href);
    url.protocol = location.protocol === "https:" ? "wss:" : "ws:";
    const next = new WebSocket(url);
    socket = next;

    timer = setTimeout(() => reconnect(), 8_000);
    next.addEventListener("close", ({ code }) => {
      if (socket === next) reconnect(code);
    });
    next.addEventListener("message", ({ data }) => {
      if (socket !== next || typeof data !== "string" || data.length > 256)
        return;
      let value: unknown;
      try {
        value = JSON.parse(data);
      } catch {
        reconnect();
        return;
      }
      const message = frame.safeParse(value);
      if (!message.success) {
        reconnect();
        return;
      }
      const event = message.data;
      if (event.type === "ready") {
        if (connected) {
          reconnect();
          return;
        }
        seat = event.seat;
        connected = true;
        clearTimeout(timer);
        timer = setTimeout(() => reconnect(4001), event.leaseMs);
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
    follow(nextSeat: number | "unknown" | null) {
      if (seat === nextSeat) return;
      close();
      seat = nextSeat;
      failures = 0;
      if (seat !== null && typeof WebSocket !== "undefined") schedule(0);
    },
    reconnect() {
      if (socket) reconnect();
    },
    wake() {
      if (seat !== null && !socket && typeof WebSocket !== "undefined")
        schedule(0);
    },
    synchronized() {
      if (connected) failures = 0;
    },
  };
}
