import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import init from "../dist/engine/sudo_core.mjs";
import type { EngineOperation } from "../engine/bridge.mts";
import type { ChoiceView, ChoiceNode } from "../engine/choice-view.mts";
import { engineCall } from "../engine/bridge.mts";
import { passEmptyInterrupts } from "../engine/battle-pace.mts";
import { actionNames, actionText, legalChoices } from "../engine/choices.mts";
import { reachCheckpoint } from "./faction-scenarios.mts";
import { copyleftMatching, copyleftReveal, copyleftRoster } from "./copyleft-fixtures.mts";

const engine = await init({
  wasmBinary: await readFile(
    new URL("../dist/engine/sudo_core.wasm", import.meta.url),
  ),
});
type FixtureAction = [seat: number, action: string];
export const expansionFixtures: { name: string; seats: number; initial: string; actions: FixtureAction[] }[] = [];
let fixtureActions: FixtureAction[] | undefined;
const call = (operation: EngineOperation, ...args: (string | number)[]) =>
  JSON.parse(engineCall(engine, operation, ...args));
function query(seat: number, command: string, prefix: string[] = []) {
  const view: ChoiceView = call("view", seat);
  return legalChoices(view, command, prefix, (commands) =>
    engineCall(engine, "probe", seat, view.revision, commands.join("\n")),
  );
}

const trace: [seat: number, command: string, args: string[]][] = [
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
  const prefix: string[] = [];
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
    const pending = engineCall(engine, "save");
    const next = passEmptyInterrupts(engine, 4, revision + 1);
    if (revision === 8) {
      assert.equal(next, revision + 1, "A playable defender Interrupt must wait");
      assert.equal(engineCall(engine, "save"), pending);
    } else {
      assert.equal(next, revision + 2, "A counter with no playable Interrupt should pass");
      assert.notEqual(call("view", 3).response?.step, "Counter");
      assert.deepEqual(call("restore", pending), {});
    }
  }
}
assert.equal(call("view", 3).battle, undefined);
assert.equal(call("view", 3).turn, 1);
assert.equal(engineCall(engine, "probe", 3, 0, "end"), "");
console.log(
  "Legal IBM setup, queue, movement, defender selection, scoped interrupts and read-only probes passed.",
);

function chooseSetup(seat: number, command: string, selection: string[] = []) {
  const prefix: string[] = [];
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
  fixtureActions?.push([seat, actionText(command, prefix)]);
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
      const { landmarkSetup: placement, nodes }: { landmarkSetup: { name: string; seat: number }; nodes: ChoiceNode[] } = call("view", 1);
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
        after.nodes.find((node: ChoiceNode) => node.landmarks.includes(expected)).id,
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
  assert(call("view", 1).nodes.every((node: ChoiceNode) => !expected.has(node.id)));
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
    const actor: ChoiceView = call("view", 1);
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
    const { hand }: ChoiceView = call("view", 1);
    chooseSetup(1, "submit", [
      String(hand.find(({ id }) => id !== payment)?.id),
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
  const roster =
    seats === 3 ? faction + " microsoft ibm" : faction + " microsoft";
  assert.deepEqual(
    call("create", 42, "campus", "base", seats, "standard", roster, 0, 0),
    {},
  );
  const initial = engineCall(engine, "save");
  fixtureActions = [];
  const key = faction === "crowdstrike" ? "crowdstrike" : faction;
  while (call("view", 1).placementSeat) {
    const seat = call("view", 1).placementSeat;
    chooseSetup(seat, "setup-" + roster.split(" ")[seat - 1]);
  }
  const phases = new Set();
  const steps = new Set();
  const used = new Set();
  const performed = [];
  for (
    let i = 0;
    i < 180 && !(phases.size === 3 && call("view", 1).active !== 1);
    i++
  ) {
    let view = call("view", 1);
    assert(view[key], "Missing expansion view for " + faction);
    const seat = view.response?.responder ?? view.active;
    view = call("view", seat);
    if (seat === 1) phases.add(view.phase);
    const names = actionNames(view);
    const ranked = seat === 1 ? [...commands, "end"] : ["end"];
    const ordered = [...new Set([...ranked, ...names])].filter((name) =>
      names.includes(name),
    );
    const state = [view.turn, view.phase, view[key]?.step, view.commands].join(
      "/",
    );
    const available = ordered.find(
      (name) =>
        (name === "end" ||
          !used.has(state + "/" + name) ||
          !query(seat, "end").complete) &&
        (query(seat, name).complete || query(seat, name).options.length),
    );
    assert(
      available,
      JSON.stringify({
        faction,
        performed,
        seat,
        commands: view.commands,
        names,
      }),
    );
    used.add(state + "/" + available);
    if (seat === 1 && commands.includes(available)) steps.add(view.phase);
    const choice: string[] = [];
    while (!query(seat, available, choice).complete) {
      const next = query(seat, available, choice).options[0];
      assert(next);
      choice.push(next.value);
    }
    performed.push([seat, available, ...choice]);
    fixtureActions.push([seat, actionText(available, choice)]);
    assert.deepEqual(
      call("action", seat, view.revision, actionText(available, choice)),
      {},
    );
  }
  assert.deepEqual(
    [...phases],
    ["Init", "Run", "Sync"],
    JSON.stringify({ faction, performed }),
  );
  assert(steps.size > 0, JSON.stringify({ faction, performed }));
  assert.notEqual(
    call("view", 1).active,
    1,
    JSON.stringify({ faction, performed }),
  );
  expansionFixtures.push({
    name: faction,
    seats,
    initial,
    actions: fixtureActions,
  });
  fixtureActions = undefined;
  console.log("Full guided turn passed for " + faction + ".");
}

function apply(seat: number, command: string, args: string[] = []) {
  let prefix: string[] = [];
  for (const arg of args) {
    assert(
      query(seat, command, prefix).options.some(({ value }) => value === arg),
      JSON.stringify({
        seat,
        command,
        prefix,
        arg,
        result: query(seat, command, prefix),
      }),
    );
    prefix = [...prefix, arg];
  }
  assert(
    query(seat, command, prefix).complete,
    JSON.stringify({ seat, command, prefix }),
  );
  fixtureActions?.push([seat, actionText(command, args)]);
  assert.deepEqual(
    call(
      "action",
      seat,
      call("view", seat).revision,
      actionText(command, args),
    ),
    {},
  );
}

function setupWorms(seed: number, roster: string, profiles: Record<number, string[]>) {
  assert.deepEqual(
    call(
      "create",
      seed,
      "campus",
      "base",
      roster.split(" ").length,
      "standard",
      roster,
      0,
      0,
      "all",
    ),
    {},
  );
  for (let view = call("view", 1); view.placementSeat; view = call("view", 1)) {
    const seat = view.placementSeat;
    const faction = roster.split(" ")[seat - 1];
    chooseSetup(
      seat,
      "setup-" + (faction === "worm-two" ? "worm" : faction),
      profiles[seat] ??
        (faction === "microsoft" ? ["A1", "A1", "A2", "B1"] : []),
    );
  }
}
const expected = {
  vagrant: "instigate",
  saboteur: "brick",
  adventurer: "improvise",
  jumper: "jump",
  cheat: "con",
  gladiator: "duel",
  jailor: "coerce",
};
for (const [profile, ability] of Object.entries(expected)) {
  let played = false;
  for (let seed = 1; seed < 100 && !played; seed++) {
    setupWorms(seed, "microsoft worm", { 2: [profile, "F2"] });
    if (call("view", 1).active !== 1) continue;
    const initial = engineCall(engine, "save");
    fixtureActions = [];
    for (let i = 0; i < 3; i++) apply(1, "end");
    apply(2, "hop", ["B3"]);
    apply(2, "end");
    const result = query(2, ability);
    if (!result.complete && !result.options.length) continue;
    chooseSetup(2, ability);
    const wasm = call("view", 2);
    assert.equal(wasm.worms[1].profile, profile);
    const record = engineCall(engine, "save");
    assert.deepEqual(call("restore", record), {});
    assert.deepEqual(call("view", 2), wasm);
    expansionFixtures.push({
      name: profile,
      seats: 2,
      initial,
      actions: fixtureActions,
    });
    fixtureActions = undefined;
    played = true;
  }
  assert(played, "No legal guided ability for " + profile);
}

let swiftPlayed = false;
for (let seed = 1; seed <= 32 && !swiftPlayed; seed++) {
  setupWorms(seed, "microsoft worm", { 2: ["ronin", "F2"] });
  if (call("view", 1).active !== 1) continue;
  const initial = engineCall(engine, "save");
  fixtureActions = [];
  for (let i = 0; i < 3; i++) apply(1, "end");
  apply(2, "hop", ["B3"]);
  for (let i = 0; i < 3; i++) apply(2, "end");
  apply(1, "end");
  apply(1, "battle", ["B3", "2"]);
  apply(2, "pass");
  assert.equal(call("view", 1).response.step, "Swift Strike");
  assert.deepEqual(query(1, "worm-battle").options, []);
  apply(2, "worm-battle", ["yes"]);
  expansionFixtures.push({
    name: "ronin",
    seats: 2,
    initial,
    actions: fixtureActions,
  });
  fixtureActions = undefined;
  swiftPlayed = true;
}
assert(swiftPlayed);

let protectorPlayed = false;
for (let seed = 1; seed <= 64 && !protectorPlayed; seed++) {
  setupWorms(seed, "microsoft worm worm-two", {
    2: ["thief", "F2"],
    3: ["arbiter", "F2"],
  });
  const first = call("view", 1);
  if (first.active !== 3) continue;
  assert.equal(first.players[2].faction, "Worm 2");
  assert.deepEqual(first.worms[1].market, first.worms[2].market);
  assert.equal(first.players[1].profile, "thief");
  assert.equal(first.players[2].profile, "arbiter");
  const initial = engineCall(engine, "save");
  fixtureActions = [];
  apply(3, "hop", ["B3"]);
  for (let i = 0; i < 3; i++) apply(3, "end");
  if (call("view", 1).active !== 2) continue;
  apply(2, "hop", ["B3"]);
  apply(2, "end");
  apply(2, "battle", ["B3", "1"]);
  apply(1, "pass");
  assert.equal(call("view", 3).response.step, "Protector");
  assert.deepEqual(query(3, "worm-battle").options, []);
  apply(1, "worm-battle", ["yes"]);
  assert.equal(call("view", 3).players[2].score, 1);
  expansionFixtures.push({
    name: "arbiter",
    seats: 3,
    initial,
    actions: fixtureActions,
  });
  fixtureActions = undefined;
  protectorPlayed = true;
}
assert(protectorPlayed);

let hostPlayed = false;
for (let seed = 1; seed <= 32 && !hostPlayed; seed++) {
  setupWorms(seed, "microsoft worm worm-two", {
    2: ["thief", "F1"],
    3: ["recycler", "F1"],
  });
  const view = call("view", 1);
  if (view.active === 1) continue;
  const options = query(view.active, "hop").options.map(({ value }) => value);
  const host = view.nodes.find(
    (node: ChoiceNode) =>
      options.includes(node.id) &&
      node.slots.some((slot) => slot?.name === "Abandoned host"),
  );
  if (!host) continue;
  apply(view.active, "hop", [host.id]);
  apply(view.active, "end");
  apply(view.active, "scan");
  const prompt = call("view", view.active);
  assert.equal(prompt.response.step, "Abandoned host");
  assert(prompt.hostOptions.length);
  assert.equal(call("view", 1).hostOptions, undefined);
  assert.deepEqual(query(1, "host").options, []);
  assert.deepEqual(call("restore", engineCall(engine, "save")), {});
  assert.deepEqual(call("view", view.active), prompt);
  const initial = engineCall(engine, "save");
  fixtureActions = [];
  apply(view.active, "host", [String(prompt.hostOptions[0].id)]);
  expansionFixtures.push({
    name: "worm-host",
    seats: 3,
    initial,
    actions: fixtureActions,
  });
  fixtureActions = undefined;
  assert.equal(
    call("view", view.active).worms[view.active - 1].modules.length,
    prompt.worms[view.active - 1].modules.length + 1,
  );
  hostPlayed = true;
}
assert(hostPlayed);
console.log(
  "Nine expansion abilities, two independent Worms, and reconnect during private host selection passed.",
);

let pairedDamage = false;
for (let seed = 1; seed <= 64 && !pairedDamage; seed++) {
  setupWorms(seed, "microsoft worm worm-two", {
    2: ["thief", "F2"],
    3: ["arbiter", "F2"],
  });
  const first = call("view", 1).active;
  if (first === 1) continue;
  apply(first, "hop", ["B3"]);
  for (let i = 0; i < 3; i++) apply(first, "end");
  const other = call("view", 1).active;
  if (other === 1) continue;
  apply(other, "hop", ["B3"]);
  apply(other, "end");
  apply(other, "battle", ["B3", String(first)]);
  apply(first, "pass");
  const view = call("view", 1);
  if (view.response?.step !== "Choose module damage") continue;
  const pending = view.response.responder;
  assert.equal(view.response.step, "Choose module damage");
  assert.deepEqual(call("restore", engineCall(engine, "save")), {});
  assert.deepEqual(call("view", 1), view);
  assert.deepEqual(query(pending === 2 ? 3 : 2, "worm-damage").options, []);
  const initial = engineCall(engine, "save");
  fixtureActions = [];
  chooseSetup(pending, "worm-damage");
  const second = call("view", 1).response;
  if (second?.step !== "Choose module damage") {
    fixtureActions = undefined;
    continue;
  }
  assert.notEqual(second.responder, pending);
  assert.deepEqual(call("restore", engineCall(engine, "save")), {});
  chooseSetup(second.responder, "worm-damage");
  assert.equal(
    call("view", 1).worms[1].damage + call("view", 1).worms[2].damage,
    0,
  );
  expansionFixtures.push({
    name: "worm-damage",
    seats: 3,
    initial,
    actions: fixtureActions,
  });
  fixtureActions = undefined;
  pairedDamage = true;
}
assert(pairedDamage);
console.log(
  "Both Worms resumed their queued module damage in seat order after restoring the record.",
);

let swarmHost = false;
for (let seed = 1; seed <= 32 && !swarmHost; seed++) {
  setupWorms(seed, "swarm aws worm worm-two", {
    1: ["A1"],
    2: ["D3"],
    3: ["thief", "F1"],
    4: ["recycler", "F2"],
  });
  if (call("view", 1).active !== 1) continue;
  chooseSetup(1, "swarm");
  for (let i = 0; i < 3; i++) apply(1, "end");
  const targets = query(1, "swarm", ["advance"]).options;
  if (!targets.some(({ value }) => value === "B2")) continue;
  apply(1, "swarm", ["advance", "B2", "1"]);
  apply(1, "end");
  const payments = query(1, "swarm", ["overload"]).options;
  const payment = payments.find(({ value }) =>
    query(1, "swarm", ["overload", value]).options.some(
      (option) => option.value === "B2",
    ),
  );
  if (!payment) continue;
  apply(1, "swarm", ["overload", payment.value, "B2"]);
  for (let i = 0; i < 35; i++) {
    const view = call("view", 1);
    if (view.hostOptions) {
      assert.equal(view.response.step, "Abandoned host");
      assert.equal(call("view", 3).hostOptions, undefined);
      assert.deepEqual(query(3, "host").options, []);
      const saved = engineCall(engine, "save");
      assert.deepEqual(call("restore", saved), {});
      assert.deepEqual(call("view", 1), view);
      fixtureActions = [];
      apply(1, "host", [String(view.hostOptions[0].id)]);
      expansionFixtures.push({
        name: "swarm-host",
        seats: 4,
        initial: saved,
        actions: fixtureActions,
      });
      fixtureActions = undefined;
      swarmHost = true;
      break;
    }
    const seat = view.response?.responder ?? view.active;
    const command = [
      "end",
      "pass",
      "swarm",
      "discard",
      "refresh",
      "trim-worm",
    ].find(
      (action) =>
        query(seat, action).complete || query(seat, action).options.length,
    );
    if (!command) break;
    chooseSetup(seat, command);
  }
}
assert(swarmHost);
console.log(
  "AI Swarm Cascade resumed a private host selection after restoring the record.",
);

const draftRoster = ["aws", "ibm", "microsoft", "att", "spacex"];
const factionKeys = new Map([
  ["AWS", "aws"],
  ["IBM", "ibm"],
  ["Microsoft", "microsoft"],
  ["AT&T", "att"],
  ["SpaceX", "spacex"],
]);
for (const seats of [2, 3, 4]) {
  for (const mode of ["standard", "draft"]) {
    const roster = draftRoster.slice(0, seats + (mode === "draft" ? 1 : 0));
    assert.deepEqual(
      call("create", 53, "campus", "base", seats, mode, roster.join(" "), 0, 0),
      {},
    );
    const initial = engineCall(engine, "save");
    fixtureActions = [];
    for (
      let view = call("view", 1);
      view.draftSeat || view.placementSeat;
      view = call("view", 1)
    ) {
      const seat = view.draftSeat ?? view.placementSeat;
      if (view.draftSeat && !view.draftPlacement) chooseSetup(seat, "draft");
      else {
        const faction =
          view.draftPlacement?.faction ?? view.players[seat - 1].faction;
        chooseSetup(seat, "setup-" + factionKeys.get(faction));
      }
    }
    if (mode === "draft")
      for (let seat = 1; seat <= seats; seat++) chooseSetup(seat, "keep");
    assert.equal(call("view", 1).turn, 1);
    expansionFixtures.push({
      name: mode + "-" + seats,
      seats,
      initial,
      actions: fixtureActions,
    });
    fixtureActions = undefined;
  }
}

// Use the pre-queue IBM rules from the native HQ casualty fixture.
assert.deepEqual(
  call("restore", "SUDO-MATCH-3\n9 42 0 0 1 0 10 6 12 0 0 0 0\n"),
  {},
);
const hqClearing = () => {
  const view: ChoiceView = call("view", 2);
  const clearing = view.nodes.find(({ id }) => id === "A1");
  assert(clearing);
  return clearing;
};
const emptySlots = hqClearing().slots;
apply(1, "setup-microsoft", ["A1", "A2", "A1", "B1"]);
assert.deepEqual(hqClearing().tokens, [
  { name: "Microsoft HQ token", faction: "Microsoft" },
]);
assert.equal(hqClearing().slots.length, emptySlots.length);
assert.deepEqual(
  hqClearing().slots.map((slot) => slot?.name),
  ["Build Server"],
);
apply(2, "setup-ibm", ["D3", "compiler"]);
for (let i = 0; i < 3; i++) apply(1, "end");
apply(2, "end");
for (const [from, to] of [
  ["D3", "C2"],
  ["C2", "B3"],
  ["B3", "B2"],
  ["B2", "A1"],
])
  assert.deepEqual(
    call("action", 2, call("view", 2).revision, `move ${from} ${to} 6`),
    {},
  );
assert.deepEqual(call("action", 2, call("view", 2).revision, "battle A1"), {});
const interruptRevision = call("view", 1).revision;
assert.equal(passEmptyInterrupts(engine, 2, interruptRevision), interruptRevision + 1);
assert.equal(call("view", 1).response?.step, "Choose losses");
const occupiedSlots = hqClearing().slots;
apply(1, "casualties", ["hq"]);
assert.equal(hqClearing().headquarters, false);
assert.deepEqual(hqClearing().tokens, []);
assert.deepEqual(hqClearing().slots, occupiedSlots);
console.log(
  "Microsoft HQ is projected as a token and its removal preserves expansion slots.",
);

for (const fixture of [copyleftReveal, copyleftMatching]) {
  assert.deepEqual(
    call("create", fixture.seed, "campus", "base", 3, "standard", copyleftRoster, 0),
    {},
  );
  reachCheckpoint(call, fixture.actions);
  type CopyleftView = ChoiceView & { log: string; deckCount: number; results?: unknown[] };
  const before: CopyleftView = call("view", 1);
  const gnu: CopyleftView = call("view", 2);
  const bystander: CopyleftView = call("view", 3);
  assert.deepEqual(before.response, { responder: 1, node: "A2", step: "Copyleft" });
  const options = query(1, "copyleft").options;
  for (const seat of [2, 3])
    assert.deepEqual(query(seat, "copyleft").options, []);

  if (fixture === copyleftMatching) {
    assert(before.hand.some(({ suit }) => suit === "Root"));
    assert.deepEqual(options.map(({ card }) => card), [19, 36, 20, 38]);
    assert.match(options[1].label, /Root Privileges/);
    const saved = engineCall(engine, "save");
    assert(call("action", 1, before.revision, "copyleft reveal").error);
    assert.equal(engineCall(engine, "save"), saved);
    apply(1, "copyleft", ["36"]);
    assert.deepEqual(call("view", 1).hand, before.hand.filter(({ id }) => id !== 36));
    assert.equal(call("view", 1).deckCount, before.deckCount);
    assert.equal(call("view", 2).sources.at(-1).id, 36);
    continue;
  }

  assert(before.hand.length > 0);
  assert.deepEqual(options, [{ value: "reveal", label: "Reveal hand to GNU" }]);
  assert(query(1, "copyleft", ["reveal"]).complete);
  assert(call("action", 3, before.revision, "copyleft reveal").error);
  assert(call("action", 1, before.revision, `copyleft ${before.hand[0].id}`).error);
  assert.equal(call("view", 1).revision, before.revision);
  apply(1, "copyleft", ["reveal"]);
  const actorAfter: CopyleftView = call("view", 1);
  const gnuAfter: CopyleftView = call("view", 2);
  const observerAfter: CopyleftView = call("view", 3);
  assert.equal(actorAfter.response, undefined);
  assert.deepEqual(actorAfter.hand, before.hand);
  assert.deepEqual(gnuAfter.hand, gnu.hand);
  assert.equal(gnuAfter.deckCount, before.deckCount - 1);
  assert.equal(gnuAfter.sources?.length, (gnu.sources?.length ?? 0) + 1);
  assert.deepEqual(gnuAfter.sources?.slice(0, -1), gnu.sources);
  assert.deepEqual(
    gnuAfter.log.slice(gnu.log.length).split("\n").filter((line) => line.startsWith("Private card: ")),
    before.hand.map(({ name, suit }) => `Private card: ${name} (${suit}).`),
  );
  for (const [previous, next] of [[before, actorAfter], [bystander, observerAfter]]) {
    const log = next.log.slice(previous.log.length);
    assert.match(log, /Added a card to the GNU Repo/);
    assert.doesNotMatch(log, /Private card:/);
    for (const result of next.results ?? []) {
      assert.doesNotMatch(JSON.stringify(result), /Private card:/);
    }
    assert.deepEqual(next.sources, []);
  }
}
console.log("GNU Copyleft requires payment when possible and reveals only to GNU otherwise.");
