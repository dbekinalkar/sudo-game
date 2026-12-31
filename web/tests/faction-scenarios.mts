type Trial = [mode: string, roster: string[], rounds: string, options?: { seed?: number; warmup?: string }];
type CheckpointEngine = {
  (name: "view", seat: number): { revision: number };
  (name: "action", seat: number, revision: number, action: string): { error?: string };
};

export const trials: Record<string, Trial> = {
  abend: [
    "standard",
    ["microsoft", "ibm"],
    `
1 setup-microsoft A1 A2 A1 B1
2 setup-ibm D3 compiler
1 end|end|end
2 submit 8 build|end|end|job 1 D3|job 1 D3 C2 3|job 1 C2|end|end
1 end|end|end
2 submit 6 battle|end|end|job 1 D3|job 1 D3 C2 1|job 1|operator provisioning|end
`,
  ],
  gnu: [
    "gnu",
    ["microsoft", "gnu"],
    `
1 setup-microsoft A1 A2 A1 B1
2 setup-gnu
1 end|end|end
2 distribute B1 1|end|end|end|end
1 end|end|end
2 clean-install B1 22 36
1 pass
2 end|train 6|end|move B1 D1 1|organize D1|end|end
`,
  ],
  thief: [
    "worm",
    ["microsoft", "worm"],
    `
1 setup-microsoft A1 A1 A2 B1
2 setup-worm thief F2
1 end|issue 47 A1|end|end
2 hop B3|end|aid 1 8|steal|end|end
`,
  ],
  ranger: [
    "worm",
    ["microsoft", "worm"],
    `
1 setup-microsoft A1 A1 A2 B1
2 setup-worm ranger F2
1 end|issue 47 A1|end|end
2 hop B3|end|terminate
1 pass
2 hideout|end
`,
  ],
  virus: [
    "virus",
    ["microsoft", "virus"],
    `
1 setup-microsoft A3 A3 B4 B3
2 setup-virus D1 Storage
1 end|issue 18 A3|end|end
2 end|store 8|infect 26 D1|replicate 6 B1|end|end|end
1 end|end|end
2 convert B1
1 pass
`,
  ],
  compile: [
    "standard",
    ["microsoft", "ibm"],
    `
1 setup-microsoft D3 C1 D2 C2
2 setup-ibm A1 compiler
1 end|compile 9 D2|end|end
2 submit 32 recruit|end|compile 8 A1|end|job 1 A1|job 2 A1|job 1 A1 A2 1|end|end
1 end|battle A2 2
2 pass
1 effect-order 2
2 effects 8
1 pass|pass
`,
  ],
};
trials.recycler = [
  "worm",
  ["microsoft", "worm"],
  trials.thief[2]
    .replace("thief", "recycler")
    .replace("aid 1 8|steal", "salvage 47|compile 8 B3"),
];

trials.copyleft = [
  "gnu",
  ["microsoft", "gnu"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-gnu
1 end|end|end
2 distribute B1 1|distribute A1 36|end|end|end|end
1 end|march B2 A1 1 A1 B1 1|copyleft 47|copyleft 18
`,
];

trials.coldStart = [
  "standard",
  ["microsoft", "ibm"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-ibm D3 compiler
1 end|end|end
2 submit 26 move|end|end|job 1 D3|job 1 D3 C2 7|job 2 C2 B4 1|end|end
1 end|march C1 D3 1|battle D3 2
2 pass
1 end|end
2 submit 6 battle|cold-start C1|end
`,
];

trials.refresh = [
  "worm",
  ["microsoft", "worm"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-worm thief F2
1 end|end|end
2 hop B3|end|scan|subroutine 1 score|worm-move A2|end|end
1 end|end|end
2 refresh 1 2 3
`,
];

trials.licenseShortage = [
  "gnu",
  ["microsoft", "gnu"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-gnu
1 end|build license A2 A2|end|end
2 end|end|end|end
1 end|build server B1 A2|end|end
2 end|end|end|end
1 end|end|discard 39|end
2 end|end|end|discard 5|end
1 end|end|discard 21|end
2 end|end|end|discard 28|end
1 end|end|discard 7|end
2 end|end|end|discard 3|end
1 licenses A2
`,
];

trials.moduleDamage = [
  "worm",
  ["microsoft", "worm"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-worm thief F2
1 end|end|end
2 hop B3|end|end|end
1 end|battle B3 2
2 pass|worm-damage 3
`,
];

trials.copyleftReveal = [
  "gnu",
  ["microsoft", "gnu"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-gnu
1 end|end|end
2 distribute A2 36|end|end|end|end
1 end|march A1 A2 1|copyleft reveal
`,
];

const garrison = (discard?: number) =>
  "1 end|roll-out|march A2 A1 1|end" +
  (discard ? "|discard " + discard : "") +
  "|end";
const commit = (...cards: number[]) =>
  "2 end|" + cards.map((card) => "commit " + card).join("|") + "|end|end|end";

trials.repoTrim = [
  "gnu",
  ["microsoft", "gnu"],
  `
1 gnu-order repo
2 trim-repo 26
1 copyleft 9
`,
  {
    warmup: `
1 setup-microsoft A1 B1 A1 A2
2 setup-gnu
${garrison()}
2 distribute B1 1|end|end|end|end
${garrison()}
2 clean-install B1 22 36
1 pass
${commit(8, 6, 26, 15)}
${garrison(47)}
${commit(23, 39)}
${garrison(46)}
${commit(21, 28)}
${garrison(7)}
${commit(3, 13)}
${garrison(18)}
${commit(32, 4)}
${garrison(12)}
${commit(37, 17)}
${garrison(41)}
${commit(25, 16)}
1 end|march A1 B1 4|copyleft 27|battle B1 2
2 pass
1 pass|battle B1 2
2 pass
`,
  },
];

export function reachCheckpoint(call: CheckpointEngine, warmup?: string) {
  if (!warmup) return;
  for (const line of warmup.trim().split("\n")) {
    const match = line.match(/^(\d+) (.+)$/);
    if (!match) throw new Error("Invalid checkpoint line: " + line);
    const [, who, actions] = match;
    const seat = Number(who);
    for (const action of actions.split("|")) {
      const { revision } = call("view", seat);
      const { error } = call("action", seat, revision, action);
      if (error)
        throw new Error(
          `Checkpoint ${revision} · seat ${seat} · ${action} · ${error}`,
        );
    }
  }
}

trials.virusCompile = [
  "virus",
  ["microsoft", "virus"],
  `
1 setup-microsoft A1 A2 A1 B1
2 setup-virus D3 Network
1 end|end|end
2 end|end|compile 50 D3|end|end
`,
  { seed: 4 },
];

trials.wormTrim = [
  "worm",
  ["microsoft", "worm"],
  `
2 trim-worm 1|end
`,
  {
    seed: 3,
    warmup: `
1 setup-microsoft A1 A2 A1 B1
2 setup-worm ranger F2
1 end|end|end
2 hop B2|end|scan|end|end
1 end|end|end
2 refresh 2|hop B3|end|scan|end|end
1 end|end|discard 49|end
2 refresh 2|hop C1|end|scan|end|discard 28
`,
  },
];
