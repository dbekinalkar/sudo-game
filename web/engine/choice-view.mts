export interface ChoiceCard {
  id: number;
  name: string;
  suit: string;
  interrupt?: boolean;
  cost?: number;
  icons?: number;
}

export interface ChoiceNode {
  id: string;
  suit: string;
  suits?: string[];
  processes: number[];
  headquarters?: boolean;
  ruler: number;
  slots: ({ name: string; owner?: number } | null)[];
  tokens?: { name: string; faction: string }[];
  landmarks: string[];
  licenses?: number;
}

interface DraftCard {
  faction: string;
  profile?: string;
  cells?: string[];
  locked?: boolean;
}

interface WormChoices {
  pawn?: string;
  market: { name: string; cost: string[]; suit: string }[];
  modules: { name: string; damaged: boolean; ready: boolean }[];
  damage?: number;
  trim?: number;
}

// Fields consumed from the native engine's seat projection by candidate builders.
export interface ChoiceView {
  revision: number;
  seat: number;
  active: number;
  commands: string;
  phase?: string;
  response?: { node?: string; step: string; responder: number };
  nodes: ChoiceNode[];
  links: { from: string; to: string; kind: string }[];
  regions: { id: string; adjacent: string[] }[];
  players: { seat: number; faction: string; profile?: string; pawn?: string; effects: ChoiceCard[] }[];
  hand: ChoiceCard[];
  discard: ChoiceCard[];
  monopolies: ChoiceCard[];
  sources?: ChoiceCard[];
  interrupts?: ChoiceCard[];
  moves?: { from: string; to: string; max: number }[];
  targets?: { node: string; defender: number }[];
  placement?: { node: string }[];
  draft?: DraftCard[];
  draftPlacement?: DraftCard;
  downlinkCard?: number;
  lossChoices?: string[];
  lossCount?: number;
  effectChoices?: number[];
  moduleChoices?: (string | number)[];
  moduleMarket: { name: string }[];
  hostOptions?: { id: number; name: string }[];
  worms?: (WormChoices | null)[];
  wormModules?: number;
  wormProfile?: string;
  wormProfiles?: string[];
  wormTakeModules?: (string | number)[];
  wormCatalog?: { name: string; modules: string[] }[];
  ibm?: { next?: string; jobs: { index: number; column: string; suit: string; done: boolean }[] };
  aws?: {
    cloud: number;
    outage: number[];
    quotas: number[];
    catalog: { id: number; name: string; tier: number; reveals: number; enabled: boolean; used: boolean }[];
    followUp?: { service: number };
  };
  att?: { hand: ChoiceCard[]; purchases?: number; prices: number[]; balance: number[]; committed: number[] };
  botnet?: unknown;
  swarm?: { orchestrator?: string; growth: string[] };
  scale?: {
    column?: number;
    workflow: { name: string }[][];
    centers: { type: string }[];
    samples: { id: number; type: string; site?: string; value?: number }[];
  };
  spacex?: { constellation?: ChoiceCard[]; deployment?: string; retaliation: string[] };
  crowdstrike?: { reserves: number; review: ChoiceCard[] };
  bears?: {
    active: number;
    cells: { name: string; site?: string }[];
    operators: number[];
    arsenal: { name: string }[];
    capture: string[];
    disperse: string[];
  };
  defenseSupport?: { hits: number; crowdstrike: number; orbital: number };
}

export interface ChoiceDomain {
  nodes: string[];
  seats: string[];
  hand: string[];
  effects: string[];
  repo: string[];
  publicCards: string[];
  possibilities: string[][];
  routes: string[][];
}

export interface ChoiceOption {
  value: string;
  label: string;
  suit?: string;
  card?: number;
  modules?: string[];
  moduleSlot?: number;
  site?: string;
  anchor?: string;
  abend?: boolean;
}

export type ChoiceProbe = (commands: string[]) => string;
