import assert from "node:assert/strict";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import createEngine from "../dist/engine/sudo_core.mjs";
import type { EngineOperation } from "../engine/bridge.mts";
import { engineCall } from "../engine/bridge.mts";
import { reachCheckpoint } from "./faction-scenarios.mts";
import {
  copyleftReveal,
  copyleftMatching,
  copyleftRoster,
} from "./copyleft-fixtures.mts";
import { actionMenu, legalChoices } from "../engine/choices.mts";
import type { ChoiceView } from "../engine/choice-view.mts";

const engine = await createEngine({
  wasmBinary: await readFile(
    new URL("../dist/engine/sudo_core.wasm", import.meta.url),
  ),
});
const call = (name: EngineOperation, ...values: (string | number)[]) =>
  JSON.parse(engineCall(engine, name, ...values));
const folder = new URL("../build/react-stories/", import.meta.url);
await mkdir(folder, { recursive: true });

const scenarios: Record<
  string,
  {
    view: ChoiceView;
    menu: ReturnType<typeof actionMenu>;
    draft?: {
      command: string;
      choices: ReturnType<typeof legalChoices>;
      next: Record<string, ReturnType<typeof legalChoices>>;
    };
  }
> = {};

function start(
  seed: number,
  roster: string,
  actions: string,
  setup = "standard",
  seats = roster.split(" ").length,
) {
  assert.deepEqual(
    call("create", seed, "campus", "base", seats, setup, roster, 0),
    {},
  );
  reachCheckpoint(call, actions);
}

function capture(name: string, seat: number, command?: string, depth = 1) {
  const view: ChoiceView = call("view", seat);
  const probe = (batch: string[]) =>
    engineCall(engine, "probe", seat, view.revision, batch.join("\n"));
  const menu = actionMenu(view, probe);
  if (!command) {
    scenarios[name] = { view, menu };
    return;
  }
  const draftCommand = command;
  const next: Record<string, ReturnType<typeof legalChoices>> = {};
  function captureChoices(prefix: string[]) {
    const choices = legalChoices(view, draftCommand, prefix, probe);
    if (prefix.length) next[JSON.stringify(prefix)] = choices;
    if (prefix.length < depth)
      for (const { value } of choices.options)
        captureChoices([...prefix, value]);
    return choices;
  }
  const choices = captureChoices([]);
  assert(choices.complete || choices.options.length, name);
  scenarios[name] = { view, menu, draft: { command, choices, next } };
}

start(28, "microsoft ibm", "");
capture("discord-campus-setup", 1, "setup-microsoft", 4);
reachCheckpoint(call, "1 setup-microsoft A1 A2 A1 B1");
capture("discord-catch-up-placement", 1);
reachCheckpoint(call, "2 setup-ibm D3 compiler");
capture("discord-catch-up-current", 1);

start(
  1,
  "botnet microsoft virus",
  `
1 setup-botnet B3 A2 A3
3 setup-virus D3 Compute
2 setup-microsoft A1 A1 A2 A2
1 end|end|end|botnet plant A2 ddos|end|end|end
3 end|end|end|end
2 end
`,
);
capture("botnet-probe-guess", 2, "probe", 3);
const beforeProbe = engineCall(engine, "save");
reachCheckpoint(call, "2 probe A2 lockout 30");
const miss: ChoiceView = call("view", 2);
const botnet: ChoiceView = call("view", 1);
assert(
  miss.nodes.find(({ id }) => id === "A2")?.tokens?.some(
    ({ name }) => name === "Face-down Payload",
  ),
);
assert(!miss.hand.some(({ id }) => id === 30));
assert(botnet.hand.some(({ id }) => id === 30));
function verifyProbeProjection(guess: string) {
  const { log, results } = call("view", 3);
  assert(log.includes(guess));
  assert(results.at(-1).text.includes(guess));
  assert(!log.includes("Prefetching"));
  assert(!results.at(-1).text.includes("Prefetching"));
  for (const seat of [1, 2]) {
    const { log } = call("view", seat);
    assert(log.includes(guess));
    assert(log.includes("disclosed Prefetching"));
  }
}
verifyProbeProjection("guessed Lockout at A2 and missed the Probe");
capture("botnet-probe-miss", 2);
capture("botnet-probe-botnet-hand", 1);
capture("botnet-probe-bystander", 3);
assert.deepEqual(call("restore", beforeProbe), {});
reachCheckpoint(call, "2 probe A2 ddos 30");
const hit: ChoiceView = call("view", 2);
assert(
  !hit.nodes.find(({ id }) => id === "A2")?.tokens?.some(
    ({ faction }) => faction === "Botnet",
  ),
);
verifyProbeProjection("guessed DDoS at A2 and removed the Payload");
capture("botnet-probe-hit", 2);

start(copyleftMatching.seed, copyleftRoster, copyleftMatching.actions);
capture("copyleft-payment", 1, "copyleft");
start(copyleftReveal.seed, copyleftRoster, copyleftReveal.actions);
capture("copyleft-prompt", 1, "copyleft");
reachCheckpoint(call, "1 copyleft reveal");
capture("copyleft-gnu", 2);
capture("copyleft-bystander", 3);

start(
  278,
  "virus microsoft ibm worm",
  `
3 setup-ibm D3 strike
4 setup-worm ranger F1
2 setup-microsoft A1 A2 A1 B1
1 setup-virus D1 Compute
3 submit 152 battle|end|end|job 1 D3 D2 3|target 1 job 1 D2
`,
);
capture("interrupt-defender", 1);
capture("interrupt-bystander", 4);
capture("ibm-resolving-job", 3);
capture("virus-garden", 1);

start(
  53,
  "aws ibm microsoft att spacex",
  `
2 draft ibm|setup-ibm A1 compiler
3 draft microsoft|setup-microsoft A3 A2 A3 B3
4 draft spacex|setup-spacex B1
1 draft aws
`,
  "draft",
  4,
);
capture("aws-homeland", 1, "setup-aws");
reachCheckpoint(call, "1 setup-aws D2 C1 D1");
capture("keep-starting-hand", 2);

start(
  28,
  "microsoft worm",
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-worm thief F2
1 end|compile 7 A1|end|end
2 hop B3|end|aid 1 23 4
`,
);
await writeFile(
  new URL("worm-market.json", folder),
  JSON.stringify(call("view", 1)),
);
capture("microsoft-services", 1);
capture("worm-inventory", 2);

start(
  58,
  "microsoft ibm",
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-ibm D3 compiler
1 end|compile 23 A1|end|end
2 submit 37 recruit|end|compile 49 D3
`,
);
capture("multi-faction-module-market", 1);

assert.deepEqual(
  call(
    "create",
    2,
    "campus",
    "base",
    3,
    "standard",
    "microsoft worm worm-two",
    0,
    0,
    "all",
  ),
  {},
);
reachCheckpoint(
  call,
  `
3 setup-worm arbiter F2
2 setup-worm thief F2
1 setup-microsoft A1 A1 A2 B1
3 hop B3|end|end|end
2 hop B3|end|battle B3 3
3 pass
2 worm-damage 1
3 worm-damage 1
2 end|end
1 end|end|end
3 end|battle B3 2
2 pass|worm-damage 2 3
`,
);
capture("worm-corrupted-inventory", 2);
reachCheckpoint(
  call,
  `
3 battle B3 2
2 pass
3 worm-damage 2
`,
);
capture("worm-empty-inventory", 2);

const expansion: [
  faction: string,
  story: string,
  placement: string,
  turn: string,
][] = [
  [
    "aws",
    "aws-services",
    "D3",
    "end|aws-recruit|aws-connect 8 A2 1|end|end|aws-enable 1 6 26",
  ],
  [
    "att",
    "att-exchange",
    "B1 B1 B1 B1 1 1 1",
    "end|att exchange B1|end|att prices 1 1 1",
  ],
  [
    "botnet",
    "botnet-payloads",
    "B3 A2 A3",
    "end|end|botnet recruit 8 Compute|end|botnet plant A2 ddos",
  ],
  [
    "swarm",
    "swarm-objective",
    "D3",
    "swarm objective 1|end|end|end|swarm advance C1 0|end|swarm overload 8 C1",
  ],
  [
    "scale",
    "scale-workflow",
    "D3 C2",
    "scale deploy C2 1 front|end|scale pack 1|end|end|end|scale move 1 C2 B3 1",
  ],
  [
    "spacex",
    "spacex-deployment",
    "A3",
    "end|spacex reinforce|end|spacex deploy A1",
  ],
  [
    "crowdstrike",
    "crowdstrike-review",
    "A3 A2",
    "crowd move 8 A2 A3 1|end|end",
  ],
];
for (const [faction, story, placement, turn] of expansion) {
  start(
    42,
    faction + " microsoft",
    `
2 setup-microsoft A1 A1 A2 A2
1 setup-${faction} ${placement}
2 end|end|end${faction === "att" ? "|end" : ""}
1 ${turn}
`,
  );
  capture(story, 1);
  if (faction === "botnet") capture("botnet-public", 2);
  if (faction === "spacex") {
    reachCheckpoint(call, "1 spacex finish pass|end");
    capture("spacex-sync", 1);
  }
}

start(
  81,
  "aws virus",
  `
1 setup-aws A1
2 setup-virus D3 Compute
1 end|aws-build 46 A1 billing|end|end|aws-enable 1 14 31|end|end|end
2 end|store 50|store 37|end|end|end
1 end|end|end|end|end|discard 10|end
2 replace A1 1
`,
);
assert.equal(call("view", 1).aws.catalog[0].broken, true);
capture("aws-service-outage", 1);
reachCheckpoint(
  call,
  `
2 end|end|end|end
1 end|end|end|aws-enable 2 46 31|end|end|end
2 end|end|end|discard 32|end
1 end|end|end|aws-enable 3 30 46
`,
);
assert.equal(call("view", 1).aws.quotas[0], 0);
assert.equal(call("view", 1).aws.catalog[0].broken, true);
capture("aws-outage-no-quota", 1);

start(
  42,
  "bears microsoft ibm",
  `
3 setup-ibm A1 compiler
2 setup-microsoft A3 A3 A2 A2
1 setup-bears thief F1 builder F2 ranger F3
3 submit 35 recruit|end|end|job 1 A1
`,
);
capture("ibm-queue", 3);
reachCheckpoint(call, "3 job 2");
capture("ibm-abend", 3);
reachCheckpoint(
  call,
  `
3 operator provisioning|end
2 end|end|end
1 bears ready 1|end|bears move A1 0
`,
);
capture("bears-cells", 1);

await writeFile(new URL("scenarios.json", folder), JSON.stringify(scenarios));
