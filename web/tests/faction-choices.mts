import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import create from "../dist/engine/sudo_core.mjs";
import type { EngineOperation } from "../engine/bridge.mts";
import type { ChoiceView } from "../engine/choice-view.mts";
import { engineCall } from "../engine/bridge.mts";
import { legalChoices } from "../engine/choices.mts";
import { reachCheckpoint, trials } from "./faction-scenarios.mts";

assert(process.argv[2], "Supply the native sudo_game executable.");
const native = resolve(process.argv[2]);
const engine = await create({
  wasmBinary: await readFile(
    new URL("../dist/engine/sudo_core.wasm", import.meta.url),
  ),
});
const call = (name: EngineOperation, ...args: (string | number)[]) => JSON.parse(engineCall(engine, name, ...args));
const directory = await mkdtemp(join(tmpdir(), "sudo-faction-options-"));
let failures = 0;
try {
  for (const [name, [mode, , rounds, options]] of Object.entries(trials)) {
    if (process.argv[3] && process.argv[3] !== name) continue;
    const seed = options?.seed ?? (name === "compile" ? 703 : 42);
    const record = join(directory, name + ".sudo");
    execFileSync(native, ["--record", record, mode, String(seed)], {
      input: "quit\n",
    });
    assert.deepEqual(call("restore", await readFile(record, "utf8")), {});
    reachCheckpoint(call, options?.warmup);
    for (const line of rounds.trim().split("\n")) {
      const match = line.match(/^(\d+) (.+)$/);
      assert(match, line);
      const [, who, joined] = match;
      const seat = Number(who);
      for (const action of joined.split("|")) {
        const view: ChoiceView = call("view", seat);
        const [command, ...args] = action.split(" ");
        const query = (prefix: string[]) =>
          legalChoices(view, command, prefix, (batch) =>
            engineCall(engine, "probe", seat, view.revision, batch.join("\n")),
          );
        const missing = args.findIndex(
          (value, i) =>
            !query(args.slice(0, i)).options.some(
              (option) => option.value === value,
            ),
        );
        const complete = query(args).complete;
        if (command === "job" && args.length === 1) {
          assert.equal(
            query(args).options.length,
            0,
            "Blocked jobs offer no targets",
          );
          assert(
            query([]).options.find((option) => option.value === args[0])?.abend,
          );
        }
        const actual = call("action", seat, view.revision, action);
        if (actual.error) {
          console.error(
            JSON.stringify({
              name,
              seed,
              revision: view.revision,
              seat,
              action,
              error: actual.error,
            }),
          );
          failures++;
          break;
        }
        // Build query answers before submitting when checking a zero-argument action.
        if (missing !== -1 || !complete) {
          console.error(
            JSON.stringify({
              name,
              seed,
              revision: view.revision,
              seat,
              action,
              missing: args[missing] ?? "confirmation",
            }),
          );
          failures++;
        }
      }
    }
  }
} finally {
  await rm(directory, { recursive: true, force: true });
}
assert.equal(failures, 0);
console.log("Faction choice prefixes match the seeded rule fixtures.");
