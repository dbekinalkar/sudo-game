export const activityClientId =
  location.hostname.match(/^(\d{17,20})\.discordsays\.com$/)?.[1] ?? null;

export async function requestApi(path, body) {
  const headers = {};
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
  let data = null;
  if (response.headers.get("Content-Type")?.includes("application/json")) {
    data = await response.json();
  }
  if (!response.ok || (data === null && response.status !== 204)) {
    throw Object.assign(
      new Error(data?.error ?? "The server could not complete the request."),
      {
        status: response.status,
        retryAfter: Number(response.headers.get("Retry-After")) || 60,
      },
    );
  }
  return { data, response };
}
