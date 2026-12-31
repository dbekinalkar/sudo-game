// Shared game help for action controls, turn sheets, and rules popovers.
import type { TurnPlan } from "../client/view.ts";
import { profileAbilities } from "./worm-profiles.mjs";
import { titleCase } from "./ui.mts";
export { profileAbilities } from "./worm-profiles.mjs";

export const wormHelp: Record<string, string> = {
  ...Object.fromEntries(Object.values(profileAbilities)),
  Brick: profileAbilities.saboteur[1],
  "Abandoned host":
    "Choose what to acquire from this host, or leave its modules in place. Available modules are visible only to you.",
  "Choose module damage":
    "Choose which of your own modules absorb damage before play continues.",
};

export const rules: Record<string, string> = {
  Move: "Move processes along a legal route. Normally you must rule the origin or destination.",
  March: "Take up to two moves as one Microsoft Run action.",
  Battle:
    "Pick an opposing faction at your clearing. The defender can play an Interrupt or pass before the dice roll.",
  Build:
    "Place a service in an open slot. Pay the required licenses from connected clearings.",
  Compile:
    "Pay the matching compilation costs shown on the card. The card then scores or resolves its effect.",
  Recruit:
    "Place available processes at a site that your faction can recruit from.",
  Pass: "Decline this response and let the current action continue.",
  "Finish phase":
    "Complete this phase and proceed to the next step shown in the turn strip.",
  "Run IBM job":
    "Work left to right through Recruit, Move, Battle, and Build. Each job’s suit limits its targets. A blocked job triggers System ABEND.",
  "Queue a job":
    "Queue one or two job cards during Init. Choose a column for each card using its suit. At most one card may be Root.",
  "Place Microsoft":
    "Choose an eligible HQ clearing and place the three starting services at connected sites with capacity.",
  "Place IBM":
    "Choose an eligible Mainframe corner and the starting operator that seeds your system jobs.",
  "Place Virus": "Choose a starting host corner and the suit you will target.",
  "Place Worm":
    "Choose a profile and starting off-grid region. A draft can assign the profile for you.",
  "Place GNU": "Set up the Repo and draw its starting source cards.",
  "Keep three":
    "Choose three starting cards to keep. The remaining cards return to the deck.",
  Draft:
    "Choose an unlocked faction, then complete its placement before the next player drafts.",
  "Place landmark":
    "Place this landmark in a clearing that meets its placement rule.",
  "Open link":
    "Spend a card to open a closed Firewall route and score one point.",
  "Roll out":
    "Recruit one process per Deployment Server, up to your available supply.",
  Licenses:
    "Place one license per License Generator while supplies last. Choose which generators receive a license if supply runs short.",
  Issue:
    "Spend a card matching a License Generator’s clearing to place a license there.",
  Admin:
    "Use Run as Administrator to spend a Root card for an extra Microsoft action.",
  "Cold start":
    "If no Mainframe remains, choose an eligible clearing for a replacement Mainframe.",
  Operator:
    "After System ABEND clears the queue and deducts points, choose the replacement System Operator who determines IBM’s system jobs.",
  Interrupt:
    "Match the battle clearing's suit or use Root. A defender may deal immediate hits, and an attacker may counter an Interrupt.",
  Exception:
    "Use Exception Handler as an Interrupt. Choose whether to spend it or pay with an eligible card.",
  Casualties:
    "Choose which eligible pieces to lose after removing any required processes.",
  "Effect order": "Choose which seat resolves its pending battle effect first.",
  "Init order": "Choose the next pending start-of-Init effect.",
  "Pre roll": "Choose the pending effect to resolve before the dice roll.",
  "Use an effect":
    "Choose an available card effect, then follow its timing, payment, and target instructions.",
  "Effect cards": "Select the cards requested by the current effect.",
  "Take monopoly": "Pay a matching card to take an available Monopoly card.",
  "Activate monopoly":
    "Play a Monopoly during Run once you meet its conditions. The card shows its victory requirement.",
  "Claim monopoly": "Resolve Privilege Claim using an available Monopoly card.",
  "Restore next":
    "Choose which clearing's pending System Restore resolves next.",
  Restore:
    "Pay an eligible card to resolve Microsoft's System Restore at the affected clearing.",
  Commit: "Commit an eligible card to the GNU Repo.",
  Distribute:
    "Choose a clearing and the required source cards to establish a Distribution.",
  "Clean install": "Pay the eligible source cards to install at a clearing.",
  Train: "Spend an eligible card to train a Maintainer.",
  Organize: "Use a GNU Sync action to organize at an eligible clearing.",
  Hop: "Move the Worm at the start of its turn to a reachable clearing or off-grid region.",
  "Worm move":
    "Exhaust a Network Interface to move. A hostile destination costs an extra interface.",
  Scan: "Exhaust a Scanner to take an abandoned host’s module and score 1 VP.",
  Aid: "Exhaust a module and give a matching card to a nearby rival. You may take one of their compiled modules.",
  Steal: wormHelp.Steal,
  Salvage: wormHelp.Salvage,
  Hideout: wormHelp.Hideout,
  Refresh:
    "Ready exhausted modules. Each ready CPU increases how many you can refresh.",
  Repair: "Exhaust a Compiler to repair a damaged Worm module.",
  "Trim inventory":
    "Remove inventory modules until your inventory fits its capacity.",
  "Trim repo": "Discard the excess source cards from the Repo.",
  "GNU order": "Choose which simultaneous effect resolves first.",
  Subroutine:
    "Run an available subroutine and choose its scoring or draw reward.",
  Terminate:
    "Remove an eligible enemy process or piece with the Worm's Terminate action.",
  Infect:
    "Reveal a matching card to place an Infected Host at a clearing you rule.",
  Replicate: "Reveal a matching card to place one Virus process at a clearing.",
  "Virus score":
    "Spend a card to score for your Infected Hosts of that suit. Once per suit each turn.",
  Store: "Reveal a Root card to place a process in Samples.",
  Raid: "Choose a Virus raid target or route. A raid can include battle.",
  Convert: "Use Virus conversion at an eligible clearing.",
  Replace:
    "Choose a clearing and an eligible service slot for Virus replacement.",
  Discard:
    "Remove a card from your hand. The game applies the current discard rules.",
  "Retry attack": "Start the offered follow-up battle at the same clearing.",
  "Build Server":
    "Activate it during Run to pay a compile cost matching this clearing’s suit.",
  "License Generator":
    "Places one license at its clearing in Init, while supplies last. Spend licenses to build services.",
  "Deployment Server":
    "Roll Out places one process here. Building more Deployment Servers also increases Microsoft’s Sync draw.",
  "Microsoft HQ":
    "This token anchors the license network and receives processes from System Restore. Other factions can move into its clearing. Microsoft alone can place pieces there.",
  Mainframe:
    "Lets IBM recruit and provides a compilation piece. Its system operator determines its queue abilities.",
  Distribution: "Provides GNU a recruitment site and a compilation piece.",
  "Infected Host":
    "Gives Virus a site to replicate from and contributes to its faction position.",
  "Abandoned host": "Occupies this slot until a rule replaces or removes it.",
  "Relay Tower": "Score at the end of Sync if you rule its site.",
  Shuttle:
    "Move with the Shuttle along its special route, subject to control. Traveling can grant a card draw.",
  "Compute Hub":
    "Adds Compute to its site. Treat it and every other Compute clearing as linked for movement, subject to normal control.",
  "Storage Hub":
    "Adds Storage to its site. Owners may move processes removed in battle at other Storage clearings here.",
  "Network Hub":
    "Adds Network to its site. In Run, spend a Network card to deploy for each other Network clearing you occupy, then battle at the Hub if able.",
  "Black Market":
    "Once in Run, if you have a piece here, spend two cards matching this clearing to draw two cards.",
  "Backup Server":
    "At the end of Sync, if you rule this clearing and have at most one card, draw one card.",
  "Build Cluster":
    "Once per turn, score one extra point if a module uses a compilation piece from this clearing.",
  "Peering Hub":
    "Once in Run, if you rule this clearing, spend a card to place one process in an adjacent clearing matching that card.",
};

export const factionNotes: Record<string, [string, string]> = {
  Microsoft: [
    "Build an infrastructure network.",
    "Collect licenses in Init, spend them on connected services in Run, then draw in Sync.",
  ],
  IBM: [
    "Put the mainframe to work.",
    "Submit jobs in Init. In Run, compile first, then resolve the queue in column order. Draw and clean up in Sync.",
  ],
  GNU: [
    "Grow a shared repository.",
    "Use source cards to install and distribute software. Train Maintainers and use them to organize or recruit in Sync.",
  ],
  Worm: [
    "Travel off-grid and pursue your profile.",
    "Refresh modules and hop in Init. Scan, run subroutines, or use your profile in Run. Trim extra cards and modules in Sync.",
  ],
  Virus: [
    "Turn exposed hosts into an advantage.",
    "Raid and convert in Init. Infect, replicate, score, or store cards in Run. Compile and draw during Sync.",
  ],
};

const spaceX: Record<string, string> = {
  compile: "Activate ground stations to pay matching compile costs.",
  reinforce: "Place one process at each StarShield station.",
  reconnect:
    "Flip any number of eligible StarShield stations to StarLink. For each flipped station, the faction that rules its clearing draws one card and can draw it from the Constellation.",
  run: "Combine Deploy and Escalate in any order.",
  deploy:
    "Move into a clearing from any number of adjacent clearings, once each. Then you may battle there or place a StarLink if you rule the clearing and it has no station.",
  move: "Move processes from another adjacent clearing into the deployment clearing.",
  finish: "Finish moving. You may battle, place a StarLink where eligible, or complete the deployment.",
  escalate:
    "Flip a StarLink to StarShield or place a StarShield on the backbone or at a SpaceX process. Recruit at each StarShield, then discard a random card if you have one.",
  retaliate: "Battle at each StarShield station where you can start a battle.",
  uplink:
    "Spend one card to score one point per StarLink matching its suit. You cannot score the Orbital suit.",
  draw: "Draw one card plus one more with 2–3 StarLinks, two more with 4–7, or three more with 8 or more. Discard down to five cards.",
};
const drawWithBonuses = "Draw one plus your uncovered draw bonuses.";
const discardToFive = "Choose cards to discard if your hand exceeds five.";

export const expansionHelp: Record<string, string> = {
  AWS: "Recruit in the Private Cloud, move through Gateways, and use cards to enable managed services.",
  "AT&T":
    "Commit a Credit to act with its owner's processes. Spend Credits and Exchanges to compile or sell.",
  Botnet:
    "Compile from ready Payloads, then flip or recruit through them. Their locations are public. Face-down types stay private.",
  "AI Swarm":
    "Cascade removes enemy infrastructure at Overloads. Choose an Objective, then use Command and Capacity modules to advance.",
  "Scale AI":
    "Deploy Labeling Centers and execute Workflow tasks in column order. Curate samples into Training Sets.",
  SpaceX:
    "StarLink adds Orbital to a clearing. StarShield replaces the printed suit. Orbital discards enter the Constellation.",
  CrowdStrike:
    "Install Detection Endpoints and flip ruled Endpoints to Prevention. Audit enemy infrastructure at Prevention Endpoints.",
  "Dancing Bears":
    "Ready one Cell at a time. Spend Arsenal modules for Operations. Reset after all three Cells retire.",
  "Buy AT&T service":
    "Data buys a public card. Transit lets you use a backbone. Lease lets you act with AT&T processes.",
  "Managed service":
    "Enabled AWS services offer additional actions. Revealing cards enables services and releases the next Quota.",
  "Service outage":
    "Choose a managed service to lose after an enemy removes an AWS center.",
  "Choose defense losses":
    "Choose how many hits are absorbed by CrowdStrike and Orbital support.",
  Bounty: "Return the removed Data Sample to an off-grid region.",
  "Fault Tolerance":
    "Choose which adjacent Overloads to remove to recruit before battle.",
  "Cell ability":
    "Choose whether the active Cell uses its ability in this battle.",
  Probe:
    "Show Botnet a matching card and guess the face-down Payload’s type. A correct guess removes the Payload and earns 1 VP. On a miss, Botnet takes the card. The guess and result are private to you and Botnet.",
  "Open access":
    "Flip a StarShield to StarLink. You may owe a card to the player who rules the station.",
};

export const expansionActions: Record<string, [string, string]> = {
  "aws-build": [
    "Build an AWS center",
    "Spend a matching card to build a Data or Billing Center.",
  ],
  "aws-recruit": [
    "Recruit to the cloud",
    "Add one process to the Private Cloud.",
  ],
  "aws-transfer": [
    "Transfer through a Gateway",
    "Move processes between the Private Cloud and a Gateway.",
  ],
  "aws-connect": [
    "Open a Gateway",
    "Spend a matching card to open a Gateway and deploy up to four processes.",
  ],
  "aws-enable": [
    "Enable a managed service",
    "Reveal cards to enable a service within its tier quota.",
  ],
  att: [
    "Carrier operations",
    "Commit Credits to act with their owners’ processes, or open an Exchange.",
  ],
  botnet: [
    "Payload operations",
    "Plant, swap, or flip Payloads and recruit when the current step allows.",
  ],
  swarm: [
    "Swarm operations",
    "Choose Objectives, use the Model Rack, and act with the Orchestrator.",
  ],
  scale: [
    "Workflow operations",
    "Deploy Centers, schedule tasks, or execute the current Workflow column.",
  ],
  crowd: [
    "CrowdStrike operations",
    "Respond to threats, manage Endpoints and Reserves, and handle Review.",
  ],
  bears: [
    "Cell operations",
    "Ready Cells, spend Arsenal modules, or manage captured Assets.",
  ],
  constellation: [
    "Draw from the Constellation",
    "Prefer the Constellation for your next draw.",
  ],
  "deck-draw": ["Draw from the Deck", "Use the main Deck for your next draw."],
  onboard: [
    "Onboard compilation",
    "Compile a card using the free suits from the Onboard effect.",
  ],
};

const optionHelp: Record<string, string> = {
  "att/draw": "Commit one Credit to draw a card.",
  "att/exchange":
    "Establish an Exchange at a clearing where AT&T has the required presence.",
  "att/recruit": "Commit a Credit to recruit using its owner's position.",
  "att/move": "Commit a Credit and take a move with its owner’s processes.",
  "att/battle": "Commit a Credit to battle from its owner’s position.",
  "att/compile": "Pay with Credits assigned to the required Exchange suits.",
  "att/sell":
    "Spend Credits against the recipe to sell rather than compile the card.",
  "att/prices":
    "Set the prices for Data, Transit, and Lease for other players.",
  "buy-att/data": "Buy a card from AT&T’s public hand.",
  "buy-att/transit": "Gain permission to move along backbones this turn.",
  "buy-att/lease": "Use AT&T’s processes for actions this turn.",
  "botnet/plant": "Place a new face-down Payload at a legal clearing.",
  "botnet/flip": "Turn a Payload face-up and apply its effect.",
  "swarm/advance": "Move the Orchestrator and accompanying processes.",
  "scale/schedule": "Assign cards to the Workflow columns.",
  "crowd/install": "Spend a matching card to install a Detection Endpoint.",
  "crowd/secure": "Flip selected eligible Endpoints to Prevention.",
  "bears/ready":
    "Choose the active Cell and, when prompted, its off-grid region.",
};

export function actionOptionDescription(command: string, value?: string) {
  return command === "spacex"
    ? spaceX[value ?? ""]
    : optionHelp[command + "/" + value];
}

export function spaceXOperationLabel(value: string) {
  if (value === "move") return "Move into clearing";
  if (value === "finish") return "Finish deployment";
  return titleCase(value);
}

export const managedServiceRules = {
  CloudFormation:
    "Reveal any card to place a Data Center or Billing Center in any clearing you rule.",
  Security: "Initiate a battle.",
  "Transit Gateway": "Take a move.",
  ECS: "Take up to two moves or initiate up to two battles.",
  "AWS Marketplace":
    "Spend one or more cards of the same suit. Score one point per card.",
  Lambda: "Take the action of an enabled Tier 1 or Tier 2 Managed Service.",
  "Direct Connect": "Score two points if all three Gateways are on the map.",
  "AWS Billing": "Score one point per Billing Center on the map.",
  EC2: "Score one point per Data Center on the map.",
};

export const moduleRules = {
  "Network Interface":
    "Move between clearings. Entering a hostile clearing can require a second interface.",
  RAM: "Each ready RAM on its track increases the inventory limit by two.",
  Debugger:
    "Terminate an enemy process or, if none is present, another enemy piece in your clearing.",
  Compiler: "Pay a compile icon or repair a damaged module.",
  Exploit:
    "Initiate battle. Undamaged Exploits count toward your maximum rolled hits.",
  CPU: "A ready CPU on its track contributes to the modules you refresh in Init.",
  "Data Cache":
    "A ready Data Cache on its track contributes to your Sync draw.",
  Scanner: "Scan an abandoned host or power your profile's special action.",
};

// Entries are ordered within each phase. An optional or conditional step can
// disappear from the authority's prompts without becoming a failed action.
export const turnPlans: Record<string, TurnPlan> = {
  Microsoft: [
    [["licenses", "Collect licenses", "Required", rules.Licenses]],
    [
      [
        "compile",
        "Compile",
        "Optional",
        "Activate Build Servers for a matching card cost.",
      ],
      [
        "run",
        "Take actions",
        "Optional",
        "March, battle, build, roll out, or issue licenses. Root cards can buy extra actions.",
      ],
    ],
    [
      ["draw", "Draw", "Automatic", drawWithBonuses],
      ["discard", "Discard to five", "If needed", discardToFive],
    ],
  ],
  IBM: [
    [
      [
        "request",
        "Request Job",
        "If needed",
        "Draw one card if your hand is empty.",
      ],
      ["submit", "Submit Jobs", "Required", rules["Queue a job"]],
      ["cold-start", "Cold Start", "If needed", rules["Cold start"]],
    ],
    [
      [
        "compile",
        "Compile",
        "Optional",
        "Activate Mainframes to pay matching compile costs. Pass to start Run Jobs.",
      ],
      ["jobs", "Run Jobs", "Required", rules["Run IBM job"]],
      ["operator", "Replace operator", "If ABEND", rules.Operator],
    ],
    [
      [
        "score",
        "Score Mainframes",
        "Automatic",
        "Score for your Mainframe track.",
      ],
      ["draw", "Draw", "Automatic", drawWithBonuses],
      ["discard", "Discard to five", "If needed", discardToFive],
    ],
  ],
  GNU: [
    [
      [
        "install",
        "Clean Install / Distribute",
        "Optional",
        "Spend matching Repo source cards to install or distribute.",
      ],
    ],
    [
      [
        "run",
        "Compile / Commit / Train",
        "Optional",
        "Compile with your network, commit cards to the Repo, or spend a card to train a Maintainer.",
      ],
    ],
    [
      [
        "maintainers",
        "Maintainer actions",
        "Optional",
        "Move, battle, recruit, or organize using your available Maintainer actions.",
      ],
      ["draw", "Draw", "Automatic", drawWithBonuses],
      ["discard", "Discard to five", "If needed", discardToFive],
    ],
  ],
  Worm: [
    [
      ["refresh", "Refresh modules", "If needed", rules.Refresh],
      ["hop", "Hop", "Optional", rules.Hop],
    ],
    [
      [
        "run",
        "Move, scan, and act",
        "Optional",
        "Run subroutines, battle, aid another faction, or use your profile ability.",
      ],
    ],
    [
      [
        "reboot",
        "Reboot",
        "If off-grid",
        "Return damaged modules when eligible.",
      ],
      [
        "draw",
        "Draw",
        "Automatic",
        "Draw one plus your ready Data Cache bonuses.",
      ],
      ["discard", "Discard to five", "If needed", discardToFive],
      ["trim", "Check module capacity", "If needed", rules["Trim inventory"]],
    ],
  ],
  SpaceX: [
    [
      [null, "Compile", "Optional", spaceX.compile],
      [null, "Reinforce", "Choose one", spaceX.reinforce],
      [null, "Reconnect", "Choose one", spaceX.reconnect],
    ],
    [
      [null, "Take up to 3 actions", null, spaceX.run],
      [null, "Deploy", "Optional", spaceX.deploy],
      [null, "Escalate", "Optional", spaceX.escalate],
    ],
    [
      [null, "Retaliate", "Required", spaceX.retaliate],
      [null, "Uplink", "Optional", spaceX.uplink],
      [null, "Draw and discard", "Required", spaceX.draw],
    ],
  ],
  Virus: [
    [
      [
        "target",
        "Target suit / empty Log",
        "Automatic",
        "Resolve the target state and the previous turn's Log.",
      ],
      [
        "raid",
        "Raid / convert",
        "Optional",
        "Raid, convert, or replace pieces as permitted.",
      ],
    ],
    [
      [
        "run",
        "Infect / replicate / score / store",
        "Optional",
        "Spend or reveal cards and use Samples as required.",
      ],
    ],
    [
      [
        "return",
        "Return revealed cards",
        "Automatic",
        "Restore this turn's revealed cards to your hand.",
      ],
      [
        "compile",
        "Compile",
        "Optional",
        "Use eligible infected hosts matching the Target Suit.",
      ],
      ["draw", "Draw", "Automatic", drawWithBonuses],
      ["discard", "Discard to five", "If needed", discardToFive],
    ],
  ],
};

export const operators: Record<string, [string, string]> = {
  compiler: ["Recruit · Move", "Ignore Legacy Overhead when compiling."],
  provisioning: ["Recruit · Battle", "Recruit two processes instead of one."],
  strike: ["Move · Battle", "Deal one extra hit when attacking."],
  salvage: [
    "Move · Build",
    "Score one extra point when you remove at least one enemy service or token in battle.",
  ],
};

export const expansionTurnPlans: Record<string, [string, string, string]> = {
  AWS: [
    "Recruit in the Private Cloud",
    "Use the Console, Managed Services, then Enable",
    "Compile or draw",
  ],
  "AT&T": [
    "Open the carrier turn",
    "Commit Credits, open Exchanges, and compile or sell",
    "Set prices and receive revenue",
  ],
  Botnet: [
    "Compile, flip a Payload, then recruit",
    "Plant and swap Payloads, move, or battle",
    "Choose Overtime or draw",
  ],
  "AI Swarm": [
    "Resolve Cascade, place Overload, then select an Objective",
    "Compile, use Command, then Advance",
    "Place Overload and score",
  ],
  "Scale AI": [
    "Deploy, Pack, then Recruit",
    "Compile, then resolve Move, Extract, and Curate",
    "Schedule and shift Workflow tasks",
  ],
  CrowdStrike: [
    "Move, recruit, battle, or install",
    "Complete Stand Down",
    "Review, Compile or Draw, Secure, then Audit",
  ],
  "Dancing Bears": [
    "Ready a Cell",
    "Move, battle, Acquire, and take Operations",
    "Recruit, resolve Reset, then draw",
  ],
};

const names: Record<string, string> = {
  march: "March",
  job: "Run IBM job",
  submit: "Queue a job",
  keep: "Keep three",
  "setup-gnu": "Place GNU",
  "setup-microsoft": "Place Microsoft",
  "setup-ibm": "Place IBM",
  "setup-virus": "Place Virus",
  "setup-worm": "Place Worm",
  "setup-aws": "Place AWS",
  "setup-att": "Place AT&T",
  "setup-botnet": "Place Botnet",
  "setup-swarm": "Place AI Swarm",
  "setup-scale": "Place Scale AI",
  "setup-spacex": "Place SpaceX",
  "setup-crowdstrike": "Place CrowdStrike",
  "setup-bears": "Place Dancing Bears",
  "worm-damage": "Choose module damage",
  "worm-battle": "Battle ability",
  host: "Abandoned host",
  "aws-service": "Managed service",
  "aws-outage": "Service outage",
  "buy-att": "Buy AT&T service",
  "support-losses": "Choose defense losses",
  "fault-tolerance": "Fault Tolerance",
  "open-access": "Open access",
  "bears-battle": "Cell ability",
  "black-market": "Black Market",
  "network-hub": "Network Hub",
  "peering-hub": "Peering Hub",
  "storage-hub": "Storage Hub",
  use: "Use an effect",
  "gnu-order": "GNU order",
  "trim-worm": "Trim inventory",
};
export const actionLabel = (command: string) =>
  names[command] ??
  expansionActions[command]?.[0] ??
  titleCase(command.replaceAll("-", " "));

export function termDescription(name: string) {
  return wormHelp[name] ?? expansionHelp[name] ?? rules[name];
}

type ActionHelpView = {
  commands: string;
  active: number;
  phase?: string | null;
  players: readonly { faction: string }[];
  response?: { step: string } | null;
  aws?: { step: number } | null;
  scale?: { column: number } | null;
  swarm?: { objective: string; step: number } | null;
  ibm?: { running: boolean } | null;
  landmarkSetup?: { name: string } | null;
  actionLimit?: number;
  actionsSpent?: number;
};

export function continueLabel(view: ActionHelpView, localCompile: boolean) {
  if (localCompile) return "Pass compile";
  const { phase, commands } = view;
  const faction = view.players[view.active - 1]?.faction;
  const next = commands
    .split(/\n|\s+\|\s+/)
    .map((prompt) => prompt.trim())
    .find((prompt) => prompt.startsWith("end to "))
    ?.slice("end to ".length);

  if (next === "continue Init") return "Finish AT&T purchases";
  if (next === "continue Sync") return "Finish Onboard";
  if (next === "draw" && phase === "Sync" && faction === "SpaceX")
    return "End Sync";
  if (
    (phase === "Init" &&
      ["begin Run", "open Console", "begin Operations"].includes(next ?? "")) ||
    (phase === "Run" && next === "begin Sync")
  )
    return "Finish " + phase;
  if (next) return titleCase(next);
  if (view.response || !phase) return "Continue";

  if (phase === "Init")
    return faction === "SpaceX" ? "Finish compiling" : "Finish Init";
  if (phase === "Run") {
    if (faction === "AWS" && view.aws?.step === 0)
      return "Advance to Managed Services";
    if (faction === "Scale AI" && view.scale?.column === 0)
      return "Advance to Extract";
    if (faction === "Scale AI" && view.scale?.column === 1)
      return "Advance to Curate";
    if (faction === "AI Swarm" && view.swarm) {
      const { objective, step } = view.swarm;
      const reordered = objective === "Reorder";
      if (step === 0) return reordered ? "Begin Advance" : "Begin Command";
      if (step === 1 && !reordered) return "Begin Advance";
      if (step === 2 && reordered) return "Begin Command";
    }
    return "Finish Run";
  }
  if (commands.trim() === "end") return "Finish Sync";
  if (faction === "CrowdStrike") return "Begin Secure";
  if (faction === "Scale AI") return "Draw cards";
  if (faction === "Botnet") return "Finish Overtime";
  return "Continue";
}

export function actionDescription(
  command: string,
  view: ActionHelpView,
  localCompile: boolean,
  confirming = false,
) {
  const faction = view.players[view.active - 1]?.faction;
  if (command === "copyleft")
    return "Add a card matching the affected clearing to the GNU Repo. Root cards match. If none match, show your hand privately to GNU, who draws one card into the Repo.";
  if (command === "place-landmark") return rules[view.landmarkSetup?.name ?? ""];
  if (command === "end") {
    if (localCompile) return "Skip optional compilation and start Run Jobs.";
    if (
      !view.response &&
      view.phase === "Run" &&
      view.ibm?.running &&
      faction === "IBM"
    )
      return "Finish the queue and enter Sync.";
    if (
      !view.response &&
      view.phase === "Run" &&
      (faction === "Microsoft" || faction === "SpaceX")
    ) {
      if (confirming && faction === "Microsoft")
        return `Enter Sync · ${Math.max(0, (view.actionLimit ?? 0) - (view.actionsSpent ?? 0))} unused actions.`;
      return "End Run and enter Sync.";
    }
    if (
      !view.response &&
      faction === "SpaceX" &&
      view.phase === "Sync" &&
      /\bend to draw\b/.test(view.commands)
    )
      return spaceX.draw;
    return null;
  }
  if (command === "compile" && !view.response) {
    const phase = ["Init", "Run", "Sync"].indexOf(view.phase ?? "");
    const step = turnPlans[faction]?.[phase]?.find(
      ([, title]) => title === "Compile",
    );
    if (step) return step[3];
  }
  if (command === "discard" && view.phase === "Sync" && !view.response)
    return discardToFive;
  return (
    wormHelp[
      command === "worm-battle" ? (view.response?.step ?? "") : actionLabel(command)
    ] ??
    expansionActions[command]?.[1] ??
    expansionHelp[actionLabel(command)] ??
    rules[actionLabel(command)]
  );
}
