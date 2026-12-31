import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import createEngine from "../dist/engine/sudo_core.mjs";
import type { EngineOperation } from "../engine/bridge.mts";
import type { ChoiceView } from "../engine/choice-view.mts";
import { engineCall } from "../engine/bridge.mts";
import { actionNames, actionText, legalChoices } from "../engine/choices.mts";

const binary = await readFile(
  new URL("../dist/engine/sudo_core.wasm", import.meta.url),
);
const newEngine = () => createEngine({ wasmBinary: binary });
const engine = await newEngine();
const call = (operation: EngineOperation, ...args: (number | string)[]) =>
  JSON.parse(engineCall(engine, operation, ...args));
assert.deepEqual(
  call(
    "create",
    42,
    "campus",
    "base",
    4,
    "standard",
    "microsoft ibm gnu virus",
    0,
    0,
  ),
  {},
);

const timings = [];
const queryTimings: number[] = [];
const desired = [
  "pass",
  "end",
  "discard",
  "licenses",
  "submit",
  "job",
  "operator",
  "setup-microsoft",
  "setup-ibm",
  "setup-gnu",
  "setup-virus",
];
const turns = 120;
for (;;) {
  const table: ChoiceView & { turn: number; winner?: number; placementSeat?: number } = call("view", 1);
  if (table.turn > turns) break;
  assert(!table.winner && timings.length < 1500);
  const seat = table.placementSeat ?? table.response?.responder ?? table.active;
  const view: ChoiceView = call("view", seat);
  const available = actionNames(view);
  function choices(command: string, prefix: string[]) {
    const start = performance.now();
    const result = legalChoices(view, command, prefix, (batch) =>
      engineCall(engine, "probe", seat, view.revision, batch.join("\n")),
    );
    queryTimings.push(performance.now() - start);
    return result;
  }
  const command = desired.find((item) => {
    if (!available.includes(item)) return false;
    const result = choices(item, []);
    return result.complete || result.options.length;
  });
  assert(command, view.commands);
  const prefix: string[] = [];
  for (;;) {
    const result = choices(command, prefix);
    if (result.complete) break;
    assert(result.options.length);
    prefix.push(result.options[0].value);
  }
  const start = performance.now();
  assert.deepEqual(
    call("action", seat, view.revision, actionText(command, prefix)),
    {},
  );
  timings.push(performance.now() - start);
}
const record = engineCall(engine, "save");
const fresh = await newEngine();
const started = performance.now();
assert.deepEqual(JSON.parse(engineCall(fresh, "restore", record)), {});
const replay = performance.now() - started;
for (const seat of [1, 2, 3, 4])
  assert.deepEqual(
    JSON.parse(engineCall(fresh, "view", seat)),
    call("view", seat),
  );
const p95 = (values: number[]) =>
  [...values].sort((a, b) => a - b)[Math.ceil(values.length * 0.95) - 1];
const recordBytes = Buffer.byteLength(record);
assert(
  Buffer.byteLength(JSON.stringify({ record })) < 8_000_000,
  "The serialized record exceeds the Cloudflare SQLite string and row limit.",
);
console.log(
  JSON.stringify(
    {
      turns,
      actions: timings.length,
      recordBytes,
      engineActionP95Ms: Number(p95(timings).toFixed(2)),
      engineChoiceP95Ms: Number(p95(queryTimings).toFixed(2)),
      engineReplayMs: Number(replay.toFixed(2)),
    },
    null,
    2,
  ),
);
