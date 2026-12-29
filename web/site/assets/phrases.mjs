import { factionTone } from "./icons.mjs";

const factionTerms = {
  Microsoft: [
    "Microsoft",
    "Microsoft HQ",
    "Deployment Server",
    "License Generator",
    "Build Server",
    "System Restore",
    "Run as Administrator",
  ],
  IBM: [
    "IBM",
    "Mainframe",
    "Mainframes",
    "System ABEND",
    "Cold Start",
    "System Operator",
    "System Operators",
    "System Job",
    "System Jobs",
  ],
  GNU: [
    "GNU",
    "Copyleft",
    "Clean Install",
    "Distribution",
    "Distributions",
    "Maintainer",
    "Maintainers",
    "Repo",
  ],
  Worm: ["Worm", "Worm pawn"],
  "Worm 2": ["Worm 2"],
  Virus: ["Virus", "Infected Host", "Infected Hosts"],
  AWS: [
    "AWS", "Private Cloud", "Managed Service", "Managed Services",
    "Data Center", "Data Centers", "Billing Center", "Billing Centers",
    "CloudFormation", "Transit Gateway", "ECS", "AWS Marketplace",
    "Lambda", "Direct Connect", "AWS Billing", "EC2",
  ],
  "AT&T": ["AT&T", "AT&T Exchange"],
  Botnet: ["Botnet", "Face-down Payload", "DDoS"],
  "AI Swarm": ["AI Swarm", "Swarm Orchestrator"],
  "Scale AI": ["Scale AI", "Labeling Center"],
  SpaceX: ["SpaceX", "StarLink", "StarShield", "Constellation"],
  CrowdStrike: ["CrowdStrike", "Detection Endpoint", "Prevention Endpoint"],
  "Dancing Bears": ["Dancing Bears", "Persistence token"],
};
export const factionForTerm = new Map(
  Object.entries(factionTerms).flatMap(([faction, terms]) =>
    terms.map((term) => [term.toLowerCase(), factionTone(faction)]),
  ),
);
export const factionPattern = new RegExp(
  "\\b(?:" +
    [...factionForTerm.keys()]
      .sort((a, b) => b.length - a.length)
      .map((phrase) => phrase.replaceAll(" ", "\\s+"))
      .join("|") +
    "|seat [1-4])\\b",
  "gi",
);
