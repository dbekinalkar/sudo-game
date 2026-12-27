// Keep browser requests same-origin. A Discord Activity can route this same
// API through its iframe's URL mapping without changing the game UI.
export async function requestApi(path, body) {
  const response = await fetch(path, {
    cache: "no-store",
    signal: AbortSignal.timeout(8000),
    ...(body === undefined
      ? {}
      : {
          method: "POST",
          headers: { "Content-Type": "application/json" },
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
