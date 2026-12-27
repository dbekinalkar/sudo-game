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

for (const [map, expected] of [
  ["firewall", "Relay Tower"],
  ["switchboard", "Shuttle"],
]) {
  let found = false;
  for (let seed = 1; seed < 30 && !found; seed++) {
    assert.deepEqual(
      call(
        "create",
        seed,
        map,
        "base",
        4,
        "advanced",
        "microsoft ibm gnu virus",
        2,
        0,
        "base",
        1,
      ),
      {},
    );
    for (let index = 0; index < 2; index++) {
      const { landmarkSetup: placement, nodes } = call("view", 1);
      assert(placement);
      const previous = nodes.find((node) =>
        node.landmarks.includes(expected),
      )?.id;
      if (placement.name !== expected) {
        chooseSetup(placement.seat, "place-landmark");
        continue;
      }
      const legal = query(placement.seat, "place-landmark").options;
      const next = legal.find((option) => option.value !== previous);
      assert(next?.site, map + " relocation uses a legal map marker");
      chooseSetup(placement.seat, "place-landmark", [next.value]);
      const after = call("view", 1);
      assert.equal(
        after.nodes.find((node) => node.landmarks.includes(expected)).id,
        next.value,
      );
      found = true;
    }
  }
  assert(found, map + " offers relocation in a seeded landmark draw");
}
for (let overlays = 0; overlays < 8; overlays++) {
  assert.deepEqual(
    call(
      "create",
      42,
      "outage",
      "base",
      4,
      "standard",
      "microsoft ibm gnu virus",
      0,
      overlays,
    ),
    {},
  );
  const expected = new Set([
    overlays & 1 ? "11" : "10",
    overlays & 2 ? "8" : "6",
    overlays & 4 ? "13" : "12",
  ]);
  assert(call("view", 1).nodes.every((node) => !expected.has(node.id)));
}
assert.equal(actionText("network-hub", ["18", "3"]), "target 3 network-hub 18");
console.log(
  "Four-seat variant maps, printed landmark relocation, and targeted Hub commands passed.",
);

for (const count of [3, 4]) {
  let tested = false;
  for (let seed = 1; seed < 500 && !tested; seed++) {
    const roster = ["ibm", "microsoft", "virus", "gnu"]
      .slice(0, count)
      .join(" ");
    assert.deepEqual(
      call("create", seed, "campus", "base", count, "advanced", roster, 1, 0),
      {},
    );
    const initial = call("view", 1);
    if (initial.active !== 1 || initial.landmarkSetup?.name !== "Network Hub")
      continue;
    chooseSetup(initial.landmarkSetup.seat, "place-landmark", ["D2"]);
    const actor = call("view", 1);
    const payment = actor.hand.find(({ suit }) =>
      ["Network", "Root"].includes(suit),
    )?.id;
    if (!payment) continue;
    chooseSetup(1, "setup-ibm", ["D3", "compiler"]);
    if (call("view", 1).placementSeat !== 2) continue;
    chooseSetup(2, "setup-microsoft", ["A1", "A2", "A1", "B1"]);
    for (let i = 2; i < count; i++) {
      const seat = call("view", 1).placementSeat;
      if (seat === 3) chooseSetup(3, "setup-virus", ["D1", "Compute"]);
      else chooseSetup(seat, "setup-gnu");
    }
    for (let seat = 1; seat <= count; seat++)
      chooseSetup(seat, "keep", seat === 1 ? [String(payment)] : []);
    const { hand } = call("view", 1);
    chooseSetup(1, "submit", [
      String(hand.find(({ id }) => id !== payment).id),
      "recruit",
    ]);
    chooseSetup(1, "end");
    chooseSetup(1, "end");
    const defenders = query(1, "network-hub", [String(payment)]);
    assert.equal(defenders.complete, false);
    assert(
      defenders.options.some(
        (option) => option.anchor === "D2" && option.value === "3",
      ),
      JSON.stringify({
        view: actionNames(call("view", 1)),
        choices: defenders,
        native: engineCall(
          engine,
          "probe",
          1,
          call("view", 1).revision,
          "target 3 network-hub " + payment,
        ),
      }),
    );
    chooseSetup(1, "network-hub", [String(payment), "3"]);
    assert.equal(call("view", 2).response.responder, 3);
    assert.deepEqual(query(2, "pass").options, []);
    tested = true;
  }
  assert(tested, "Seeded Network Hub battle for " + count + " seats");
}
console.log(
  "Network Hub targeting and waiting seats passed with three and four players.",
);

const factionTurns = {
  aws: ["aws-recruit", "aws-connect", "aws-enable"],
  att: ["att"],
  botnet: ["botnet"],
  swarm: ["swarm"],
  scale: ["scale"],
  spacex: ["spacex"],
  crowdstrike: ["crowd"],
  bears: ["bears"],
};
for (const [faction, commands] of Object.entries(factionTurns)) {
  const seats = faction === "bears" ? 3 : 2;
  const roster = seats === 3 ? faction + " microsoft ibm" : faction + " microsoft";
  assert.deepEqual(call("create", 42, "campus", "base", seats, "standard", roster, 0, 0), {});
  const key = faction === "crowdstrike" ? "crowdstrike" : faction;
  while (call("view", 1).placementSeat) {
    const seat = call("view", 1).placementSeat;
    chooseSetup(seat, "setup-" + roster.split(" ")[seat - 1]);
  }
  const phases = new Set();
  const steps = new Set();
  const used = new Set();
  const performed = [];
  for (let i = 0; i < 180 && !(phases.size === 3 && call("view", 1).active !== 1); i++) {
    let view = call("view", 1);
    assert(view[key], "Missing expansion view for " + faction);
    const seat = view.response?.responder ?? view.active;
    view = call("view", seat);
    if (seat === 1) phases.add(view.phase);
    const names = actionNames(view);
    const ranked = seat === 1 ? [...commands, "end"] : ["end"];
    const ordered = [...new Set([...ranked, ...names])].filter((name) => names.includes(name));
    const state = [view.turn, view.phase, view[key]?.step, view.commands].join("/");
    const available = ordered.find((name) =>
      (name === "end" || !used.has(state + "/" + name) || !query(seat, "end").complete) &&
      (query(seat, name).complete || query(seat, name).options.length));
    assert(available, JSON.stringify({ faction, performed, seat, commands: view.commands, names }));
    used.add(state + "/" + available);
    if (seat === 1 && commands.includes(available)) steps.add(view.phase);
    const choice = [];
    while (!query(seat, available, choice).complete) {
      const next = query(seat, available, choice).options[0];
      assert(next);
      choice.push(next.value);
    }
    performed.push([seat, available, ...choice]);
    assert.deepEqual(call("action", seat, view.revision, actionText(available, choice)), {});
  }
  assert.deepEqual([...phases], ["Init", "Run", "Sync"], JSON.stringify({ faction, performed }));
  assert(steps.size > 0, JSON.stringify({ faction, performed }));
  assert.notEqual(call("view", 1).active, 1, JSON.stringify({ faction, performed }));
  console.log("Full guided turn passed for " + faction + ".");
}
