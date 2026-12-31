import assert from "node:assert/strict";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import createEngine from "../dist/engine/sudo_core.mjs";
import type { EngineOperation } from "../engine/bridge.mts";
import { engineCall } from "../engine/bridge.mts";
import { reachCheckpoint } from "./faction-scenarios.mts";

const engine = await createEngine({
  wasmBinary: await readFile(new URL("../dist/engine/sudo_core.wasm", import.meta.url)),
});
const call = (name: EngineOperation, ...values: (string | number)[]) => JSON.parse(engineCall(engine, name, ...values));
assert.deepEqual(call("create", 28, "campus", "base", 2, "standard", "microsoft worm", 0), {});
reachCheckpoint(call, `
1 setup-microsoft A1 A2 A1 B1
2 setup-worm thief F2
1 end|compile 7 A1|end|end
2 hop B3|end|aid 1 23 4
`);
const folder = new URL("../build/react-stories/", import.meta.url);
await mkdir(folder, { recursive: true });
await writeFile(new URL("worm-market.json", folder), JSON.stringify(call("view", 1)));
