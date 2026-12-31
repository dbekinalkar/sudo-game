import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import createEngine from "../dist/engine/sudo_core.mjs";
import type { EngineOperation } from "../engine/bridge.mts";
import type { ChoiceView, ChoiceProbe } from "../engine/choice-view.mts";
import { engineCall } from "../engine/bridge.mts";
import { legalChoices } from "../engine/choices.mts";

const wasmBinary = await readFile(
  new URL("../dist/engine/sudo_core.wasm", import.meta.url),
);
const create = () => createEngine({ wasmBinary });
let engine = await create();
const call = (operation: EngineOperation, ...args: (number | string)[]) =>
  JSON.parse(engineCall(engine, operation, ...args));
const view = (seat: number): ChoiceView & { winner?: number; victory?: string; log: string; map: string; battle?: { responder: number } } => call("view", seat);
const start = (
  seed: number,
  roster: string[],
  setup = "standard",
  map = "campus",
  deck = "base",
) => {
  assert.deepEqual(
    call("create", seed, map, deck, roster.length, setup, roster.join(" "), 0),
    {},
  );
};
const fixtures = await readFile(
  new URL("../../game/tests/terminal_victory.py", import.meta.url),
  "utf8",
);
const scenarios: [number, string[], string, string][] = [
  [42, ["microsoft", "ibm"], "ROUNDS", "Points"],
  [53, ["microsoft", "gnu", "worm"], "THREE_SEAT_POINTS", "Points"],
  [56, ["microsoft", "gnu", "worm", "virus"], "FOUR_SEAT_MONOPOLY", "Monopoly"],
];
assert(process.argv[2], "Supply the native sudo_game executable.");
const native = resolve(process.argv[2]);
const python = process.env.PYTHON ?? "python3";
const nativeLogFixture = `
import json, sys
from terminal_victory import ROUNDS, THREE_SEAT_POINTS, FOUR_SEAT_MONOPOLY, replay, replay_multiplayer
executable, fixture, count, seed = sys.argv[1:]
if fixture == "ROUNDS":
    logs = replay(executable, "standard")
else:
    logs = replay_multiplayer(executable, int(count), seed, globals()[fixture])
print(json.dumps(logs))
`;

function act(seat: number, command: string) {
  const revision = view(seat).revision;
  const reply = call("action", seat, revision, command);
  assert.deepEqual(
    reply,
    {},
    `seat ${seat} at ${revision} · ${command} · ${reply.error}`,
  );
  assert.equal(view(seat).revision, revision + 1);
}

async function replayState(seats: number[]) {
  const views = seats.map(view);
  const record = engineCall(engine, "save");
  engine = await create();
  assert.deepEqual(call("restore", record), {});
  assert.deepEqual(seats.map(view), views);
}

for (const [seed, roster, name, outcome] of scenarios) {
  if (name === "ROUNDS") {
    const temporary = await mkdtemp(join(tmpdir(), "sudo-wasm-replay-"));
    try {
      const record = join(temporary, "standard.sudo");
      execFileSync(native, ["--record", record, "standard", String(seed)], {
        input: "quit\n",
      });
      assert.deepEqual(call("restore", await readFile(record, "utf8")), {});
    } finally {
      await rm(temporary, { recursive: true, force: true });
    }
  } else {
    start(seed, roster);
  }
  const script = fixtures.match(
    new RegExp(`^${name} = """([\\s\\S]*?)"""`, "m"),
  )?.[1];
  assert(script, name);
  for (const [index, line] of script.trim().split("\n").entries()) {
    const step = line.match(/^(\d+) (.+)$/);
    assert(step, line);
    const [, seat, commands] = step;
    for (const action of commands.split("|")) {
      const actor = Number(seat);
      const current = view(actor);
      const [command, ...args] = action.split(" ");
      const probe: ChoiceProbe = (batch) =>
        engineCall(engine, "probe", actor, current.revision, batch.join("\n"));
      for (const [index, value] of args.entries()) {
        const choice = legalChoices(
          current,
          command,
          args.slice(0, index),
          probe,
        );
        assert(
          choice.options.some((option) => option.value === value),
          `${action} choice ${index + 1}`,
        );
      }
      assert(legalChoices(current, command, args, probe).complete, action);
      act(actor, action);
    }
    if (index === roster.length - 1)
      await replayState(roster.map((_, seat) => seat + 1));
  }
  assert.equal(view(1).winner, 1);
  assert.equal(view(1).victory, outcome);
  const logs = roster.map((_, index) => view(index + 1).log.trimEnd());
  const expected: string[] = JSON.parse(
    execFileSync(
      python,
      [
        "-c",
        nativeLogFixture,
        native,
        name,
        String(roster.length),
        String(seed),
      ],
      {
        cwd: new URL("../../game/tests/", import.meta.url),
        encoding: "utf8",
        env: { ...process.env, PYTHONDONTWRITEBYTECODE: "1" },
      },
    ),
  );
  assert.deepEqual(
    logs,
    expected.map((log) =>
      log
        .replace(/^\x1b\[H\x1b\[2J/, "")
        .replace(/\n\nEnter to return\s*$/, "")
        .trimEnd(),
    ),
  );
}

const combat: [number, string][] = [
  [3, "setup-ibm D3 strike"],
  [4, "setup-worm ranger F1"],
  [2, "setup-microsoft A1 A2 A1 B1"],
  [1, "setup-virus D1 Compute"],
  [3, "submit 152 battle"],
  [3, "end"],
  [3, "end"],
  [3, "job 1 D3 D2 3"],
  [3, "target 1 job 1 D2"],
];
start(278, ["virus", "microsoft", "ibm", "worm"]);
for (const [seat, action] of combat) act(seat, action);
assert.equal(view(1).battle?.responder, 1);
assert(view(1).interrupts?.some((card) => card.id === 2));
assert.equal(view(4).interrupts, undefined);
const rejected = call("action", 4, view(4).revision, "pass");
assert(rejected.error.includes("designated seat"));
act(1, "interrupt 2");
assert.equal(view(3).battle?.responder, 3);
assert.deepEqual(view(3).interrupts, []);
assert.equal(view(4).interrupts, undefined);
await replayState([1, 2, 3, 4]);
act(3, "pass");

assert.deepEqual(
  call(
    "create",
    73,
    "campus",
    "base",
    3,
    "draft",
    "microsoft ibm gnu virus worm",
    0,
    0,
  ),
  {},
);
const drafter = [1, 2, 3].find((seat) =>
  view(seat).commands.startsWith("draft "),
);
assert(drafter);
const locked = view(drafter).draft?.find((card) => card.locked);
assert(locked);
assert.equal(locked.profile, "thief");
assert(
  call("action", drafter, 0, "draft " + locked.faction.toLowerCase()).error,
);
act(drafter, "draft ibm");
assert.match(view(drafter).commands, /^setup-ibm/);
await replayState([1, 2, 3]);
act(drafter, "setup-ibm D3 compiler");

start(56, ["microsoft", "gnu", "worm", "virus"], "advanced");
for (const [seat, action] of [
  [1, "setup-microsoft A1 A2 A1 B1"],
  [3, "setup-worm ranger F1"],
  [4, "setup-virus D3 Compute"],
  [2, "setup-gnu"],
] as const)
  act(seat, action);
const kept = view(4)
  .hand.slice(0, 3)
  .map((card) => card.id);
act(4, `keep ${kept.join(" ")}`);
await replayState([1, 2, 3, 4]);
assert.deepEqual(
  view(4).hand.map((card) => card.id),
  kept,
);
assert.match(view(2).log, /Seat 4 selected a starting hand/);

for (const map of [
  "campus",
  "backbone",
  "switchboard",
  "firewall",
  "outage",
  "partition",
]) {
  for (const deck of ["base", "extensions", "automation"]) {
    start(42, ["microsoft", "ibm"], "standard", map, deck);
    const current = view(1);
    assert.equal(current.map.toLowerCase(), map);
    assert.equal(current.nodes.length, 12);
    assert(current.links.length && current.regions.length);
  }
}
for (let overlays = 0; overlays < 8; overlays++) {
  assert.deepEqual(
    call(
      "create",
      42,
      "outage",
      "base",
      2,
      "standard",
      "microsoft ibm",
      0,
      overlays,
    ),
    {},
  );
  const { nodes } = view(1);
  const covered = [
    overlays & 1 ? "11" : "10",
    overlays & 2 ? "8" : "6",
    overlays & 4 ? "13" : "12",
  ];
  assert(nodes.every((node) => !covered.includes(node.id)));
  assert.equal(
    nodes
      .flatMap((node) => node.slots)
      .filter((slot) => slot?.name === "Abandoned host").length,
    4,
  );
}
assert(call("restore", "invalid record").error);
console.log(
  "Seeded 2–4 seat WASM victories, battle and private-hand restore, and map/deck loading passed.",
);

// Replay the native public Firewall scenario to verify that ordering prompts
// expose the authorized responders and each response exposes only its effects.
const orderedRecord = await mkdtemp(join(tmpdir(), "sudo-ordered-effects-"));
try {
  const filename = join(orderedRecord, "effects.sudo");
  execFileSync(native, ["--record", filename, "standard", "703"], {
    input: "quit\n",
  });
  assert.deepEqual(call("restore", await readFile(filename, "utf8")), {});
} finally {
  await rm(orderedRecord, { recursive: true, force: true });
}
for (const [seat, action] of [
  [1, "setup-microsoft D3 C1 D2 C2"],
  [2, "setup-ibm A1 compiler"],
  [1, "end"],
  [1, "compile 9 D2"],
  [1, "end"],
  [1, "end"],
  [2, "submit 32 recruit"],
  [2, "end"],
  [2, "compile 8 A1"],
  [2, "end"],
  [2, "job 1 A1"],
  [2, "job 2 A1"],
  [2, "job 1 A1 A2 1"],
  [2, "end"],
  [2, "end"],
  [1, "end"],
  [1, "battle A2"],
  [2, "pass"],
] as const)
  act(seat, action);
function projectedChoices(seat: number, command: string, prefix: string[] = []) {
  const current = view(seat);
  return legalChoices(current, command, prefix, (batch) =>
    engineCall(engine, "probe", seat, current.revision, batch.join("\n")),
  );
}
assert.deepEqual(projectedChoices(2, "effect-order").options, []);
assert(
  projectedChoices(1, "effect-order").options.some(
    (option) => option.value === "2",
  ),
);
act(1, "effect-order 2");
assert.deepEqual(projectedChoices(1, "effects").options, []);
assert.deepEqual(
  projectedChoices(2, "effects").options.map((option) => option.value),
  ["8"],
);
assert(projectedChoices(2, "effects", ["8"]).complete);
act(2, "effects 8");
assert(projectedChoices(1, "effects", ["9"]).complete);
console.log("Public effect ordering and per-seat battle choices passed.");
