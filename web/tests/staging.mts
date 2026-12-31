import assert from "node:assert/strict";
import { setTimeout as delay } from "node:timers/promises";
import { chromium } from "playwright-core";

const origin = new URL(process.argv[2]).origin;
const room = "/rooms/" + "0".repeat(32);

for (let attempt = 0; ; attempt++) {
  const response = await fetch(origin + "/api/v1/rooms", { cache: "no-store" });
  if (response.status === 401) break;
  assert(attempt < 12, "The staging room gate did not activate.");
  await delay(2000);
}
for (const path of ["/api/v1/rooms", "/api/v1" + room + "/join"]) {
  const result = await fetch(origin + path, {
    method: "POST",
    headers: { Origin: origin, "Content-Type": "application/json" },
    body: JSON.stringify({ seat: 1 }),
  });
  assert.equal(result.status, 401);
}

const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH,
});
try {
  const page = await browser.newPage();
  const apiCalls: string[] = [];
  page.on("request", (request) => {
    if (request.url().startsWith(origin + "/api/"))
      apiCalls.push(request.url());
  });
  for (const path of ["/", room, "/my-rooms"]) {
    await page.goto(origin + path);
    await page.getByRole("heading", { name: "SUDO staging" }).waitFor();
    assert.equal(
      await page.getByRole("button", { name: "Create room" }).count(),
      0,
    );
  }
  const gate = page.getByRole("heading", { name: "SUDO staging" });
  await page.goBack();
  assert.equal(new URL(page.url()).pathname, room);
  await gate.waitFor();
  await page.goForward();
  assert.equal(new URL(page.url()).pathname, "/my-rooms");
  await gate.waitFor();
  await page.reload();
  await gate.waitFor();
  assert.equal(
    apiCalls.length,
    0,
    "Opening staging should use only static assets",
  );

  // Let the actual staging Worker initiate OAuth, without completing the consent screen.
  await page.route("https://discord.com/**", (route) => route.abort());
  const signIn = page.waitForRequest((request) =>
    request.url().startsWith("https://discord.com/oauth2/authorize?"),
  );
  await page.getByRole("button", { name: "Sign in with Discord" }).click();
  const authorize = new URL((await signIn).url());
  assert.equal(
    authorize.searchParams.get("redirect_uri"),
    origin + "/api/v1/auth/discord/callback",
  );
  assert.equal(authorize.searchParams.get("scope"), "identify");
  assert.deepEqual(apiCalls, [origin + "/api/v1/auth/discord/start"]);
  console.log(
    "Anonymous staging opened without API requests. Guest room calls were rejected and explicit Discord sign-in started.",
  );
} finally {
  await browser.close();
}
