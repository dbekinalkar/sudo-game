import type { Meta, StoryObj } from "@storybook/react-vite";
import { Button, MatchUI } from "../components";
import type { MatchAssets } from "../components";
import { Players, TurnSheet } from "../factions";
import { ModuleMarket } from "../module-market";
import type { MatchView } from "../view";

interface StoryProps {
  view: MatchView;
  assets: MatchAssets;
  pane?: "market" | "players" | "sheet" | "choices";
  width?: number;
}

function SeededPane({ view, assets, pane = "market", width }: StoryProps) {
  const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;
  return (
    <div
      className="match-app"
      style={{ ...(width ? { width } : {}), minHeight: 540 }}
    >
      <div
        className={
          reducedMotion ? "match-shell reduce-map-motion" : "match-shell"
        }
      >
        <MatchUI value={{ assets, players: view.players }}>
          {pane === "market" && <ModuleMarket view={view} />}
          {pane === "players" && (
            <Players view={view} player={view.players[1]} />
          )}
          {pane === "sheet" && (
            <TurnSheet
              view={view}
              player={view.players[0]}
              diagnostics={false}
              choice={{ pending: false, choose() {} }}
            />
          )}
          {pane === "choices" && (
            <aside className="map-dock">
              <div className="action-scroll">
                <Button data-choice-state="selectable">
                  Choose a module to compile
                </Button>
                <Button data-choice-state="selected">Choose a clearing</Button>
                <Button data-choice-state="unavailable" disabled>
                  Battle
                </Button>
              </div>
            </aside>
          )}
        </MatchUI>
      </div>
    </div>
  );
}

const meta = {
  title: "SUDO/Match panes",
  component: SeededPane,
  parameters: { layout: "fullscreen" },
  loaders: [
    async () => {
      const assetModule = "/site/match-assets.mjs";
      const fixture = await fetch("/seeded/worm-market.json");
      if (!fixture.ok) throw new Error("Build the WASM story fixture first.");
      const { matchAssets } = await import(/* @vite-ignore */ assetModule);
      return { view: await fixture.json(), assets: matchAssets };
    },
  ],
  render: (args, { loaded }) => (
    <SeededPane {...args} view={loaded.view} assets={loaded.assets} />
  ),
} satisfies Meta<typeof SeededPane>;

export default meta;
type Story = StoryObj<typeof meta>;
type Example = Omit<Story, "args"> & { args?: Partial<StoryProps> };

export const ModuleMarketWithOwnership: Example = {};
export const CrowdedWormInventory: Example = { args: { pane: "players" } };
export const TurnSheetAtPhoneWidth: Example = {
  args: { pane: "sheet", width: 390 },
};
export const ActionStates: Example = { args: { pane: "choices", width: 390 } };
