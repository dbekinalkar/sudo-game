import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import init from "../dist/engine/sudo_core.mjs";
import { engineCall } from "../engine/bridge.mjs";
import { actionNames, actionText, legalChoices } from "../engine/choices.mjs";

const engine = await init({
  wasmBinary: await readFile(
    new URL("../dist/engine/sudo_core.wasm", import.meta.url),
  ),
});
const call = (operation, ...args) =>
  JSON.parse(engineCall(engine, operation, ...args));
function query(seat, command, prefix = []) {
  const view = call("view", seat);
  return legalChoices(view, command, prefix, (commands) =>
    engineCall(engine, "probe", seat, view.revision, commands.join("\n")),
  );
}

const trace = [
  [3, "setup-ibm", ["D3", "strike"]],
  [4, "setup-worm", ["ranger", "F1"]],
  [2, "setup-microsoft", ["A1", "A2", "A1", "B1"]],
  [1, "setup-virus", ["D1", "Compute"]],
  [3, "submit", ["152", "battle"]],
  [3, "end", []],
  [3, "end", []],
  [3, "job", ["1", "D3", "D2", "3"]],
  [3, "job", ["1", "D2", "1"]],
  [1, "interrupt", ["2"]],
  [3, "pass", []],
];
assert.deepEqual(
  call(
    "create",
    278,
    "campus",
    "base",
    4,
    "standard",
    "virus microsoft ibm worm",
    0,
    0,
  ),
  {},
);
for (const [revision, [seat, command, args]] of trace.entries()) {
  const before = engineCall(engine, "save");
  const prefix = [];
  for (const value of args) {
    const result = query(seat, command, prefix);
    assert(
      result.options.some((option) => option.value === value),
      JSON.stringify({ command, prefix, value, result }),
    );
    prefix.push(value);
  }
  assert(query(seat, command, prefix).complete, `${command} ${prefix}`);
  assert.equal(engineCall(engine, "save"), before);
  assert.deepEqual(
    call("action", seat, revision, actionText(command, args)),
    {},
  );
  if (revision === 8 || revision === 9) {
    const bystander = call("view", 4);
    assert.equal(bystander.turn, 1);
    assert.deepEqual(actionNames(bystander), []);
    assert.equal(bystander.interrupts, undefined);
    assert.deepEqual(query(4, "interrupt").options, []);
    assert.equal(bystander.ibm.lastColumn.toLowerCase(), "battle");
    assert.equal(bystander.ibm.lastIndex, 1);
  }
}
assert.equal(call("view", 3).battle, undefined);
assert.equal(call("view", 3).turn, 1);
assert.equal(engineCall(engine, "probe", 3, 0, "end"), "");
console.log(
  "Legal IBM setup, queue, movement, defender selection, scoped interrupts and read-only probes passed.",
);

function chooseSetup(seat, command, selection = []) {
  const prefix = [];
  while (!query(seat, command, prefix).complete) {
    const choices = query(seat, command, prefix);
    const desired = selection[prefix.length];
    const selected = desired
      ? choices.options.find(({ value }) => value === desired)
      : choices.options[0];
    assert(selected, JSON.stringify({ seat, command, prefix, choices }));
    prefix.push(selected.value);
  }
  const before = call("view", seat);
  assert.deepEqual(
    call("action", seat, before.revision, actionText(command, prefix)),
    {},
  );
}

for (const faction of [
  "aws",
  "att",
  "botnet",
  "swarm",
  "scale",
  "spacex",
  "crowdstrike",
  "bears",
]) {
  assert.deepEqual(
    call(
      "create",
      42,
      "campus",
      "base",
      2,
      "standard",
      "microsoft " + faction,
      0,
      0,
    ),
    {},
  );
  for (let step = 0; step < 2; step++) {
    const seat = call("view", 1).placementSeat;
    chooseSetup(seat, seat === 1 ? "setup-microsoft" : "setup-" + faction);
  }
  assert.equal(call("view", 1).turn, 1);
}

assert.deepEqual(
  call(
    "create",
    42,
    "campus",
    "base",
    3,
    "standard",
    "microsoft worm worm-two",
    0,
    0,
    "att",
  ),
  {},
);
for (let step = 0; step < 3; step++) {
  const view = call("view", 1);
  const seat = view.placementSeat;
  chooseSetup(
    seat,
    seat === 1 ? "setup-microsoft" : "setup-worm",
    seat === 2 ? ["vagrant"] : seat === 3 ? ["arbiter"] : [],
  );
}
assert.match(engineCall(engine, "save"), /^SUDO-MATCH-7\n/);

assert.deepEqual(
  call("create", 42, "campus", "base", 2, "draft", "microsoft ibm aws", 0, 0),
  {},
);
assert.equal(call("view", 1).draft.length, 3);
for (let step = 0; step < 2; step++) {
  const view = call("view", 1);
  chooseSetup(view.draftSeat, "draft");
  const pending = call("view", 1).draftPlacement;
  const record = engineCall(engine, "save");
  assert.deepEqual(call("restore", record), {});
  assert.deepEqual(call("view", 1).draftPlacement, pending);
  chooseSetup(view.draftSeat, "setup-" + pending.faction.toLowerCase());
}
assert.deepEqual(call("view", 1).keepReady, [false, false]);
chooseSetup(1, "keep");
const observer = call("view", 2);
assert.deepEqual(observer.keepReady, [true, false]);
assert.equal(observer.hand.length, 5);
chooseSetup(2, "keep");
assert.equal(call("view", 2).turn, 1);
console.log(
  "Expansion placement and two-seat draft, reconnect, and private keep-three passed.",
);
