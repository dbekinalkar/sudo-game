import { readPreview } from "../site/preview.mjs";
import { loadEngine } from "./engine.mjs";

export { Room } from "./room.mjs";

let preview;
const sessionCookie = "sudo_guest";
const operations = {
  lobby: "GET",
  view: "GET",
  join: "POST",
  ready: "POST",
  configure: "POST",
  start: "POST",
  action: "POST",
  choices: "POST",
};

function failure(error, status, headers = {}) {
  return Response.json(
    { error },
    { status, headers: { "Cache-Control": "no-store", ...headers } },
  );
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === "/api/preview") {
      if (request.method !== "GET")
        return failure("Use GET", 405, { Allow: "GET" });
      preview ??= loadEngine();
      return Response.json(readPreview(await preview));
    }

    const create = url.pathname === "/api/v1/rooms";
    const route = url.pathname.match(
      /^\/api\/v1\/rooms\/([a-f0-9]{32})\/([a-z]+)$/,
    );
    const operation = create ? "create" : route?.[2];
    const method = create
      ? "POST"
      : Object.hasOwn(operations, operation)
        ? operations[operation]
        : null;
    if (!method) return failure("Unknown API route", 404);
    if (request.method !== method)
      return failure(`Use ${method}`, 405, { Allow: method });

    const origin = request.headers.get("Origin");
    if ((method === "POST" || origin) && origin !== url.origin)
      return failure("Origin mismatch.", 403);
    if (request.headers.get("Sec-Fetch-Site") === "cross-site")
      return failure("Cross-site API requests are blocked.", 403);

    const client = request.headers.get("CF-Connecting-IP") ?? "local";
    const limiter = create ? env.ROOM_CREATION_LIMIT : env.GUEST_REQUEST_LIMIT;
    if (!(await limiter.limit({ key: client })).success)
      return failure("Too many guest requests. Try again in a minute.", 429, {
        "Retry-After": "60",
      });

    let body = {};
    if (method === "POST") {
      if (!request.headers.get("Content-Type")?.startsWith("application/json"))
        return failure("Use application/json.", 415);
      const reader = request.body?.getReader();
      if (!reader) return failure("Invalid request.", 400);
      let bytes = 0;
      const decoder = new TextDecoder();
      let text = "";
      try {
        while (true) {
          const chunk = await reader.read();
          if (chunk.done) break;
          bytes += chunk.value.byteLength;
          if (bytes > 8192) {
            await reader.cancel();
            return failure("Request too large.", 413);
          }
          text += decoder.decode(chunk.value, { stream: true });
        }
        body = JSON.parse(text + decoder.decode());
      } catch {
        return failure("Invalid JSON.", 400);
      }
      if (!body || typeof body !== "object" || Array.isArray(body))
        return failure("Invalid request.", 400);
    }

    // Allocate identities server-side. A new token becomes useful only once
    // the room stores it as a member.
    let session = request.headers
      .get("Cookie")
      ?.match(/(?:^|;\s*)sudo_guest=([a-f0-9]{32})(?:;|$)/)?.[1];
    const issueSession = !session && (create || operation === "join");
    const token = () => crypto.randomUUID().replaceAll("-", "");
    if (issueSession) session = token();
    const room = create ? token() : route[1];
    const stub = env.ROOMS.get(env.ROOMS.idFromName(room));
    const result = await stub.fetch("https://room.internal/request", {
      method: "POST",
      body: JSON.stringify({ operation, session, body }),
    });
    if (!result.ok || (!create && !issueSession)) return result;
    const headers = new Headers(result.headers);
    if (issueSession) {
      const secure = url.protocol === "https:" ? "; Secure" : "";
      headers.set(
        "Set-Cookie",
        `${sessionCookie}=${session}; Path=/; HttpOnly; SameSite=Lax; Max-Age=604800${secure}`,
      );
    }
    if (create) headers.set("Location", `/rooms/${room}`);
    return new Response(result.body, { status: result.status, headers });
  },
};
