import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { once } from "node:events";
import { mkdtemp, rm } from "node:fs/promises";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import { fileURLToPath } from "node:url";

const web = fileURLToPath(new URL("..", import.meta.url));
const temporary = await mkdtemp(join(tmpdir(), "sudo-worker-check-"));
const wrangler = process.env.SUDO_WRANGLER_PATH ?? "npx";
const wranglerArgs = wrangler === "npx" ? ["--no-install", "wrangler"] : [];

async function startWorker(persist: string, variables: string[] = []) {
  const socket = createServer().listen(0, "127.0.0.1");
  await once(socket, "listening");
  const address = socket.address();
  assert(address && typeof address !== "string");
  const { port } = address;
  await new Promise((resolve) => socket.close(resolve));
  const url = "http://127.0.0.1:" + port;
  const worker = spawn(
    wrangler,
    [
      ...wranglerArgs,
      "dev",
      "--var",
      "LOCAL_GUEST_HOSTS:true",
      "--ip",
      "127.0.0.1",
      "--port",
      String(port),
      "--persist-to",
      join(temporary, persist),
      ...variables,
    ],
    { cwd: web, detached: true, stdio: ["ignore", "pipe", "pipe"] },
  );
  let output = "";
  let workerError: Error | undefined;
  worker.on("error", (error) => (workerError = error));
  for (const stream of [worker.stdout, worker.stderr])
    stream.on("data", (data) => (output = (output + data).slice(-10000)));
  const stop = async () => {
    if (worker.exitCode !== null || worker.signalCode !== null || !worker.pid)
      return;
    const exited = once(worker, "exit");
    process.kill(-worker.pid, "SIGTERM");
    await exited;
  };
  try {
    for (let retry = 0; retry < 120; retry++) {
      if (workerError) throw workerError;
      if (worker.exitCode !== null) break;
      const ready = await fetch(url, {
        signal: AbortSignal.timeout(500),
      }).catch(() => null);
      if (ready?.ok) {
        await ready.body?.cancel();
        return { url, stop };
      }
      await delay(250);
    }
    throw new Error("Development Worker did not start locally.\n" + output);
  } catch (error) {
    await stop();
    throw error;
  }
}

async function test(file: string, url: string, args: string[] = [], environment: NodeJS.ProcessEnv = {}) {
  const child = spawn(process.execPath, ["tests/" + file, url, ...args], {
    cwd: web,
    stdio: "inherit",
    env: { ...process.env, ...environment },
  });
  const [code] = await once(child, "exit");
  assert.equal(code, 0, file);
}

async function checkFailedBundle() {
  const child = spawn(
    wrangler,
    [
      ...wranglerArgs,
      "deploy",
      "--env",
      "staging",
      "--dry-run",
      "--assets",
      join(temporary, "absent-assets"),
    ],
    { cwd: web, stdio: ["ignore", "pipe", "pipe"] },
  );
  let output = "";
  for (const stream of [child.stdout, child.stderr])
    stream.on("data", (data) => (output += data));
  const [code] = await once(child, "close");
  assert.notEqual(code, 0, "An incomplete deployment bundle should fail");
  assert.match(output, /absent-assets/);
}

let worker;
try {
  const base = join(temporary, "base.json");
  const expansion = join(temporary, "expansion.json");
  worker = await startWorker("durable-state");
  await test("smoke.mts", worker.url);
  await test("rooms.mts", worker.url, ["save", base]);
  await test("rooms.mts", worker.url, ["save-expansion", expansion]);
  await worker.stop();

  worker = await startWorker("durable-state");
  await checkFailedBundle();
  await test("rooms.mts", worker.url, ["restore", base]);
  await test("rooms.mts", worker.url, ["restore", expansion]);
  await test("browser.mts", worker.url);
  await worker.stop();

  const subscriptions = ["--var", "ROOM_WEBSOCKETS:true"];
  worker = await startWorker("advanced-setup", subscriptions);
  await test("room-events.mts", worker.url);
  await test("browser-setup.mts", worker.url);
  await worker.stop();

  // Desktop and touch are separate playtests. Give each its own local rate budget.
  worker = await startWorker("touch", subscriptions);
  await test("browser.mts", worker.url, [], { SUDO_MOBILE: "1" });
  await worker.stop();

  worker = await startWorker("short-lived-rooms", [
    ...subscriptions,
    "--var",
    "ROOM_TTL_SECONDS:2",
  ]);
  await test("rooms.mts", worker.url, ["expiry"]);
  await test("room-events.mts", worker.url, ["expiry"]);
  await test("rooms.mts", worker.url, ["rate"]);
} finally {
  await worker?.stop();
  await rm(temporary, { recursive: true, force: true });
}
