import { checkRequest, checkResponse, errorSchema } from "./react/room-data.mjs";

export const activityClientId =
  location.hostname.match(/^(\d{17,20})\.discordsays\.com$/)?.[1] ?? null;

export type ApiError = Error & { status: number; retryAfter: number };

export function apiFailure(error: unknown): ApiError | undefined {
  return error instanceof Error &&
    "status" in error && typeof error.status === "number" &&
    "retryAfter" in error && typeof error.retryAfter === "number"
    ? error as ApiError
    : undefined;
}

export async function requestApi<T = unknown>(path: string, body?: unknown) {
  checkRequest(path, body);
  const headers: Record<string, string> = {};
  if (activityClientId) headers["X-Sudo-Activity"] = "1";
  if (body !== undefined) headers["Content-Type"] = "application/json";
  const response = await fetch(path, {
    cache: "no-store",
    signal: AbortSignal.timeout(8000),
    headers,
    ...(body === undefined
      ? {}
      : {
          method: "POST",
          body: JSON.stringify(body),
        }),
  });
  let data: unknown = null;
  if (response.headers.get("Content-Type")?.includes("application/json")) {
    data = await response.json();
  }
  if (!response.ok || (data === null && response.status !== 204)) {
    const failure = errorSchema.safeParse(data);
    throw Object.assign(
      new Error(failure.success ? failure.data.error : "The server could not complete the request."),
      {
        status: response.status,
        retryAfter: Number(response.headers.get("Retry-After")) || 60,
      },
    );
  }
  if (response.status !== 204) checkResponse(path, body, data);
  return { data: data as T, response };
}
