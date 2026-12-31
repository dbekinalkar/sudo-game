export interface Card {
  id: number;
  name: string;
  suit: string;
}

export interface Player {
  seat: number;
  faction: string;
  profile?: string;
  pawn?: string;
  score: number;
  scoreRemoved: boolean;
  handCount: number;
  reserve?: number;
  processReserve?: number;
  repoCount?: number;
  maintainers?: number;
  samples?: number;
  effects: Card[];
}

export interface ModuleEntry {
  name: string;
  ready: boolean;
}

interface WormModule extends ModuleEntry {
  starting: boolean;
  damaged: boolean;
}

interface Subroutine {
  name: string;
  suit: string;
  cost: string[];
}

interface Worm {
  profile: string;
  modules: WormModule[];
  relationships: string[];
  damage: number;
  completed: Subroutine[];
  market?: Subroutine[];
}

export interface ManagedService {
  id: number;
  name: string;
  tier: number;
  reveals: number;
  broken: boolean;
  enabled: boolean;
  used: boolean;
}

export type TurnPlan = readonly (readonly TurnStep[])[];
type TurnStep = readonly [
  key: string | null,
  title: string,
  kind?: string | null,
  detail?: string,
];
export interface CardRule {
  type: string;
  cost: string;
  effect: string;
}

export interface ModuleChoice {
  options?: { moduleSlot?: number; value: string }[];
  pending: boolean;
  choose: (value: string) => void;
}

export interface MatchView {
  seat: number;
  active: number;
  phase?: string;
  step?: string;
  winner?: number;
  response?: { responder: number; node?: string; step: string } | null;
  skippedSteps?: string[];
  details?: string;
  sources?: Card[];
  players: Player[];
  nodes: { tokens?: { faction: string; name: string }[] }[];
  moduleMarket?: { name: string; available: number; owners: number[] }[];
  worms?: (Worm | null)[];
  microsoftTracks?: Record<
    string,
    { placed: boolean; points: number; draws: number }[]
  >;
  virusGarden?: {
    hosts: number[];
    points: number[];
    targetSuit: string;
    exposed: boolean;
    matchingClearings?: string[];
  };
  ibm?: {
    operator?: string;
    next?: string;
    running: boolean;
    lastColumn: string;
    lastIndex: number;
    jobs: { index: number; suit: string; column: string; done: boolean }[];
  };
  aws?: {
    catalog: ManagedService[];
    outage: number[];
    cloud: number;
    quotas: number[];
    revealed: Card[];
  };
  att?: {
    prices: number[];
    balance: number[];
    committed: number[];
    payments: number[];
    exchangeSupply: number[];
    hand: Card[];
  };
  botnet?: { supply: number; ownSupply?: number[] };
  swarm?: {
    command: string[];
    capacity: string[];
    objective: string;
    pending: string[];
    roll: number;
    loot: number;
  };
  scale?: {
    workflow: { name: string; used: boolean }[][];
    training: number[];
    centers: { type: string; site: string; reverse: boolean }[];
    samples: { type: string; site: string; value?: number }[];
  };
  spacex?: { constellation: Card[]; drawConstellation: boolean };
  crowdstrike?: { reserves: number; review: Card[] };
  bears?: {
    arsenal: ModuleEntry[];
    cells: { name: string; ready: boolean; ability: string }[];
    active: number;
    assets: { owner: number }[];
  };
}
