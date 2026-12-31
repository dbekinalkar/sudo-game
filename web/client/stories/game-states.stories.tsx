import { useRef, useState } from "react";
import type { Meta, StoryObj } from "@storybook/react-vite";
import { ActionRail } from "../action-rail";
import type { ActionControls } from "../action-rail";
import { Board } from "../board";
import type { BoardControls } from "../board";
import { MatchUI } from "../components";
import type { MatchAssets } from "../components";
import { Players, TurnSheet } from "../factions";
import { ModuleMarket } from "../module-market";
import { Hand, TurnLog } from "../match-views";
import { isProbePayment } from "../match-state";
import type { ActionMenu, LegalChoices, MatchProjection } from "../protocol";

type Pane =
  | "actions"
  | "board"
  | "board-actions"
  | "hand"
  | "log"
  | "modules"
  | "players"
  | "sheet";
type Snapshot = {
  view: MatchProjection &
    ActionControls["view"] &
    BoardControls["view"] &
    Parameters<Resources["help"]["continueLabel"]>[0];
  menu: ActionMenu;
  draft?: {
    command: string;
    choices: LegalChoices;
    next: Record<string, LegalChoices>;
  };
};
type Resources = {
  assets: MatchAssets;
  help: typeof import("../../site/descriptions.mts");
  board: typeof import("../../site/board.mts");
  landscapes: BoardControls["landscapes"];
};

interface ExampleArgs {
  fixture: string;
  pane: Pane;
  width?: number;
  playerSeat?: number;
}

function GameState({
  snapshot,
  resources,
  pane,
  width,
  playerSeat,
}: Omit<ExampleArgs, "fixture"> & {
  snapshot: Snapshot;
  resources: Resources;
}) {
  const { view, menu, draft } = snapshot;
  const { assets, help, board, landscapes } = resources;
  const player = view.players[(playerSeat ?? view.seat) - 1];
  const keeping = Boolean(view.keepReady && !view.keepReady[view.seat - 1]);
  const [selected, setSelected] = useState<string | null>(null);
  const [prefix, setPrefix] = useState<string[]>([]);
  const [handIndex, setHandIndex] = useState(0);
  const container = useRef<HTMLDivElement>(null);
  const [kept, setKept] = useState<ReadonlySet<string>>(new Set());
  const [list, setList] = useState(false);
  const abend = view.results
    ?.at(-1)
    ?.changes.find(({ kind }) => kind === "abend");
  const combined = pane === "board-actions";
  const choices = prefix.length
    ? draft?.next[JSON.stringify(prefix)]
    : draft?.choices;
  const handPayment = Boolean(
    draft && isProbePayment({ command: draft.command, prefix }),
  );
  const choose = (value: string) => {
    const next = [...prefix, value];
    const answer = draft?.next[JSON.stringify(next)];
    if (!draft || !answer) return;
    if (isProbePayment({ command: draft.command, prefix: next }))
      setHandIndex(
        Math.max(
          0,
          view.hand.findIndex((card) =>
            answer.options.some((option) => option.card === card.id),
          ),
        ),
      );
    setPrefix(next);
  };
  const nop = () => {};
  const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;

  return (
    <div
      ref={container}
      className="match-app"
      style={{ width, minHeight: 540 }}
    >
      <div
        className={
          "match-shell" +
          (reducedMotion ? " reduce-map-motion" : "") +
          (combined ? " board-workspace" : "")
        }
      >
        <MatchUI value={{ assets, players: view.players }}>
          {pane === "players" && <Players view={view} player={player} />}
          {pane === "modules" && <ModuleMarket view={view} />}
          {pane === "sheet" && (
            <TurnSheet
              view={view}
              player={player}
              diagnostics={false}
              choice={{ pending: false, choose: nop }}
            />
          )}
          {pane === "log" && <TurnLog transcript={view.log} />}
          {(pane === "hand" || handPayment) && (
            <Hand
              controls={{
                cards: view.hand,
                phone: Boolean(width && width <= 760),
                index: handIndex,
                keeping,
                kept,
                canCompile: menu.actions.includes("compile"),
                loadingActions: false,
                sending: false,
                payment: handPayment
                  ? { options: choices?.options ?? [], pending: false, choose }
                  : undefined,
                focusCard(index) {
                  setHandIndex(
                    Math.max(0, Math.min(view.hand.length - 1, index)),
                  );
                  container.current
                    ?.querySelector<HTMLElement>("#phone-hand")
                    ?.focus({ preventScroll: true });
                },
                toggleKeep(id) {
                  const next = new Set(kept);
                  if (next.has(id)) next.delete(id);
                  else if (next.size < 3) next.add(id);
                  setKept(next);
                },
                confirmKeep: nop,
                compile: nop,
              }}
            />
          )}
          {(pane === "board" || (combined && !handPayment)) && (
            <section
              className="board-surface"
              aria-label={"Board · " + view.map}
            >
              <Board
                controls={{
                  view,
                  landscapes,
                  draw: board.drawBoard,
                  regionPosition: board.regionPosition,
                  selected,
                  options: choices?.options ?? [],
                  list,
                  pick(site) {
                    const option = combined
                      ? choices?.options.find((option) => option.site === site)
                      : undefined;
                    if (option) choose(option.value);
                    else setSelected(site);
                  },
                  deselect: () => setSelected(null),
                  choose: combined ? choose : setSelected,
                  choiceLabel: choices?.label,
                  pending: false,
                  selectedSites: null,
                  toggleList: () => setList(!list),
                  openCard: nop,
                  phone: false,
                  actionLabel: "Actions",
                  openActions: nop,
                }}
              />
            </section>
          )}
          {(pane === "actions" || combined) && (
            <aside className="map-dock" aria-label="Match actions">
              <ActionRail
                controls={{
                  view,
                  draft: draft && {
                    ...draft,
                    prefix,
                    labels: prefix.map((value, index) => {
                      const previous = index
                        ? draft.next[JSON.stringify(prefix.slice(0, index))]
                        : draft.choices;
                      return (
                        previous.options.find(
                          (option) => option.value === value,
                        )?.label ?? value
                      );
                    }),
                    choices,
                  },
                  abendPoints: abend?.pointsLost,
                  board: combined && !handPayment,
                  tab: handPayment ? "Hand" : "Actions",
                  actionKey: draft?.command ?? "",
                  sending: false,
                  loadingActions: false,
                  actionsLoaded: true,
                  canCompile: menu.actions.includes("compile"),
                  canPass: menu.actions.includes("end"),
                  actions: menu.actions.flatMap<
                    ActionControls["actions"][number]
                  >((command) =>
                    command === "spacex"
                      ? (menu.spaceXOperations ?? []).map(
                          ({ value, legal }) => ({
                            command,
                            option: value,
                            legal,
                          }),
                        )
                      : [{ command, legal: true }],
                  ),
                  keeping,
                  diagnostics: false,
                  label: help.actionLabel,
                  operationName: help.spaceXOperationLabel,
                  description: (command, localCompile, advance) =>
                    help.actionDescription(
                      command,
                      view,
                      localCompile,
                      advance,
                    ) ?? undefined,
                  optionInfo: help.actionOptionDescription,
                  advance: (localCompile) =>
                    help.continueLabel(view, localCompile),
                  termInfo: help.termDescription,
                  selectHand: nop,
                  selectBoard: nop,
                  choose,
                  confirm: nop,
                  cancel: () => setPrefix([]),
                  back: () => setPrefix(prefix.slice(0, -1)),
                  activate: nop,
                  play: nop,
                }}
              />
            </aside>
          )}
        </MatchUI>
      </div>
    </div>
  );
}

const meta = {
  title: "SUDO/Game states",
  parameters: { layout: "fullscreen" },
  loaders: [
    async () => {
      const assetModule = "/site/match-assets.mjs";
      const helpModule = "/site/descriptions.mjs";
      const boardModule = "/site/board.mjs";
      const positionsModule = "/site/positions.mjs";
      const [response, { matchAssets }, help, board, { landscapes }] =
        await Promise.all([
          fetch("/seeded/scenarios.json"),
          import(/* @vite-ignore */ assetModule),
          import(/* @vite-ignore */ helpModule),
          import(/* @vite-ignore */ boardModule),
          import(/* @vite-ignore */ positionsModule),
        ]);
      if (!response.ok) throw new Error("Build the WASM story fixtures first.");
      return {
        scenarios: await response.json(),
        resources: { assets: matchAssets, help, board, landscapes },
      };
    },
  ],
  render: ({ fixture, ...args }, { loaded }) => {
    const snapshot = loaded.scenarios[fixture];
    if (!snapshot) throw new Error(`Unknown game state: ${fixture}`);
    return (
      <GameState
        key={fixture}
        {...args}
        snapshot={snapshot}
        resources={loaded.resources}
      />
    );
  },
} satisfies Meta<ExampleArgs>;

export default meta;
type Story = StoryObj<ExampleArgs>;

export const CopyleftMatchingCard: Story = {
  args: { fixture: "copyleft-payment", pane: "actions" },
};
export const CopyleftRevealPrompt: Story = {
  args: { fixture: "copyleft-prompt", pane: "actions" },
};
export const CopyleftGnuPrivateLog: Story = {
  name: "Copyleft · GNU private log",
  args: { fixture: "copyleft-gnu", pane: "log" },
};
export const CopyleftBystanderLog: Story = {
  args: { fixture: "copyleft-bystander", pane: "log" },
};
export const InterruptDefender: Story = {
  args: { fixture: "interrupt-defender", pane: "actions" },
};
export const InterruptBystander: Story = {
  args: { fixture: "interrupt-bystander", pane: "actions" },
};
const phoneViewport = (width = 390) =>
  ({
    parameters: {
      viewport: {
        options: {
          phone: {
            name: "Phone",
            styles: { width: width + "px", height: "844px" },
          },
        },
      },
    },
    globals: { viewport: { value: "phone", isRotated: false } },
  }) satisfies Pick<Story, "parameters" | "globals">;

export const PhoneHandCarousel: Story = {
  ...phoneViewport(),
  name: "Phone hand · Cycle cards",
  args: { fixture: "spacex-deployment", pane: "hand", width: 390 },
};
export const AdvancedKeepThreeOnPhone: Story = {
  ...phoneViewport(),
  args: { fixture: "keep-starting-hand", pane: "hand", width: 390 },
};
export const AwsHomelandPlacement: Story = {
  name: "AWS · Advanced homeland placement",
  args: { fixture: "aws-homeland", pane: "board" },
};
export const MicrosoftServiceTracks: Story = {
  args: { fixture: "microsoft-services", pane: "players" },
};
export const IbmSystemAbend: Story = {
  name: "IBM · System ABEND",
  args: { fixture: "ibm-abend", pane: "actions" },
};
export const VirusGarden: Story = {
  args: { fixture: "virus-garden", pane: "players" },
};
export const WormInventory: Story = {
  args: { fixture: "worm-inventory", pane: "players" },
};
export const WormCorruptedInventory: Story = {
  name: "Worm · Corrupted modules",
  args: { fixture: "worm-corrupted-inventory", pane: "players" },
};
export const WormEmptyInventory: Story = {
  ...phoneViewport(),
  name: "Worm · Empty inventory on phone",
  args: { fixture: "worm-empty-inventory", pane: "players", width: 390 },
};
export const ModulesWithMultipleOwners: Story = {
  name: "Modules · Microsoft and IBM ownership",
  args: { fixture: "multi-faction-module-market", pane: "modules" },
};
export const ModulesWithCorruptedWormCopies: Story = {
  name: "Modules · Corrupted Worm copies",
  args: { fixture: "worm-corrupted-inventory", pane: "modules" },
};
export const GnuSourceCards: Story = {
  name: "GNU · Source cards",
  args: { fixture: "copyleft-gnu", pane: "players" },
};
export const GnuSourcesOnPhone: Story = {
  ...phoneViewport(),
  name: "GNU · Source cards on phone",
  args: { fixture: "copyleft-gnu", pane: "players", width: 390 },
};
export const GnuSourcesFromOpponent: Story = {
  name: "GNU · Source count from an opponent",
  args: { fixture: "copyleft-bystander", pane: "players", playerSeat: 2 },
};
export const AwsManagedServices: Story = {
  name: "AWS · Managed services",
  args: { fixture: "aws-services", pane: "players" },
};
export const AwsManagedServicesOnPhone: Story = {
  ...phoneViewport(387),
  name: "AWS · Managed services on phone",
  args: { fixture: "aws-services", pane: "players", width: 387 },
};
export const AwsBrokenService: Story = {
  name: "AWS · Broken CloudFormation",
  args: { fixture: "aws-service-outage", pane: "players" },
};
export const AwsOutageNoQuota: Story = {
  name: "AWS · Service outage, no tier quota left",
  args: { fixture: "aws-outage-no-quota", pane: "players" },
};
export const AttExchange: Story = {
  name: "AT&T · Exchange",
  args: { fixture: "att-exchange", pane: "players" },
};
export const BotnetPayloads: Story = {
  args: { fixture: "botnet-payloads", pane: "players" },
};
export const BotnetProbeGuess: Story = {
  name: "Botnet · Guess a hidden Payload",
  args: { fixture: "botnet-probe-guess", pane: "board-actions" },
};
export const BotnetProbeHit: Story = {
  name: "Botnet · Correct Payload guess",
  args: { fixture: "botnet-probe-hit", pane: "log" },
};
export const BotnetProbeMiss: Story = {
  name: "Botnet · Incorrect Payload guess",
  args: { fixture: "botnet-probe-miss", pane: "log" },
};
export const BotnetProbeMissAsBotnet: Story = {
  name: "Botnet · Card gained from an incorrect guess",
  args: { fixture: "botnet-probe-botnet-hand", pane: "hand" },
};
export const BotnetProbeBystander: Story = {
  name: "Botnet · Bystander log after a Probe",
  args: { fixture: "botnet-probe-bystander", pane: "log" },
};
export const SwarmObjective: Story = {
  name: "AI Swarm · Objective",
  args: { fixture: "swarm-objective", pane: "players" },
};
export const ScaleWorkflow: Story = {
  name: "Scale AI · Workflow",
  args: { fixture: "scale-workflow", pane: "players" },
};
export const SpaceXDeployment: Story = {
  name: "SpaceX · Deployment in progress",
  args: { fixture: "spacex-deployment", pane: "actions" },
};
export const SpaceXTurnSheet: Story = {
  name: "SpaceX · Turn sheet",
  args: { fixture: "spacex-deployment", pane: "sheet" },
};
export const CrowdStrikeReview: Story = {
  args: { fixture: "crowdstrike-review", pane: "players" },
};
export const DancingBearsCells: Story = {
  args: { fixture: "bears-cells", pane: "players" },
};

export const DancingBearsArsenalOnPhone: Story = {
  ...phoneViewport(),
  name: "Dancing Bears · Arsenal on phone",
  args: { fixture: "bears-cells", pane: "players", width: 390 },
};

export const IbmRunningQueue: Story = {
  name: "IBM · Running queue",
  args: { fixture: "ibm-queue", pane: "players" },
};
export const IbmQueueOnPhone: Story = {
  ...phoneViewport(),
  name: "IBM · Job queue on phone",
  args: { fixture: "ibm-resolving-job", pane: "players", width: 390 },
};
export const BotnetPublicPayloads: Story = {
  name: "Botnet · Opponent view",
  args: { fixture: "botnet-public", pane: "board" },
};
export const SpaceXSync: Story = {
  name: "SpaceX · Sync",
  args: { fixture: "spacex-sync", pane: "actions" },
};
