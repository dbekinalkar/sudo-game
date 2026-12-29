import { suitClass, suitIcons } from "./assets/icons.mjs";
export { suitClass, suitIcons } from "./assets/icons.mjs";
import { catalog } from "./cards.mjs";
import { element as h, panel } from "./ui.mjs";

export const rules = {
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
    "Execute an unfinished job in the current column. The job's suit determines eligible targets.",
  "Queue a job":
    "Spend a card to enqueue a job using its suit. Choose the column to determine its effect.",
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
    "Pay one card to open a closed link you can access. Score one point.",
  "Roll out":
    "Recruit one process per Deployment Server, up to your available supply.",
  Licenses:
    "Allocate your remaining licenses among eligible License Generators.",
  Issue:
    "Spend a card matching a License Generator’s clearing to place a license there.",
  Admin:
    "Use Run as Administrator to spend a Root card for an extra Microsoft action.",
  "Cold start":
    "Choose a legal site to recover IBM's Mainframe when the queue calls for a Cold Start.",
  Operator: "Choose the system operator that determines IBM's system jobs.",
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
  Steal:
    "Exhaust a Scanner to take a random card from a rival at your clearing.",
  Salvage:
    "Exhaust a Scanner to recover a matching or Root card from the discard pile.",
  Hideout: "Exhaust a Scanner to repair up to three modules and enter Sync.",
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

const factionNotes = {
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

const flavor = {
  "Kernel Interrupt": "The scheduler has other plans.",
  Firewall: "Some packets never make it through.",
  "Cron Job": "It runs whether you remember it or not.",
  SSH: "A narrow door into a larger system.",
  "Packet Sniffer": "Traffic tells a story.",
};

export function cardRule(card) {
  return catalog[card.name + ":" + card.suit];
}

export function suitBadge(suit) {
  return h(
    "span",
    { class: "suit-tag " + suitClass(suit) },
    `${suitIcons[suit] ?? "◇"} · ${suit}`,
  );
}

function compileCost(cost) {
  if (cost === "—") return "Not applicable";
  if (cost === "0" || cost?.toLowerCase() === "free") return "Free";
  return (
    cost?.split(" + ").map((part) => {
      const [suit] = part.split(" ");
      return h(
        "span",
        { class: suitClass(suit) },
        h("span", { "aria-hidden": "true" }, suitIcons[suit] ?? "◇"),
        " " + part,
      );
    }) ?? "Unknown"
  );
}

export function cardTile(card, action) {
  const rule = cardRule(card);
  return h(
    "article",
    {
      class: "card-tile " + suitClass(card.suit),
      "data-card": card.id,
      tabindex: -1,
    },
    suitBadge(card.suit),
    h("h3", {}, card.name),
    rule
      ? h(
          "dl",
          { class: "card-facts" },
          h("dt", {}, "Type"),
          h("dd", {}, rule.type),
          h("dt", {}, "Compile cost"),
          h("dd", { class: "compile-cost" }, compileCost(rule.cost)),
        )
      : null,
    h(
      "p",
      {},
      rule?.effect ?? "See its faction reference for timing and cost.",
    ),
    flavor[card.name] ? h("p", { class: "flavor" }, flavor[card.name]) : null,
    action,
  );
}

export function factionGuide(name) {
  const note = factionNotes[name === "Worm 2" ? "Worm" : name];
  if (!note) return null;
  return panel(
    name,
    h("p", { class: "flavor" }, note[0]),
    h("p", {}, note[1]),
  );
}
