import { flushSync } from "react-dom";
import { createRoot } from "react-dom/client";
import { MatchUI } from "./components";
import type { MatchAssets } from "./components";
import { FactionTabs, Players, TurnSheet } from "./factions";
import { ModuleMarket } from "./module-market";
import type { MatchView, ModuleChoice } from "./view";

export type Pane =
  | { name: "Modules" }
  | { name: "Players"; seat: number; choose: (seat: number) => void }
  | {
      name: "Faction";
      seat: number;
      choose: (seat: number) => void;
      choice: ModuleChoice;
      diagnostics: boolean;
    };

export function mountMatchPane(container: HTMLElement, assets: MatchAssets) {
  const root = createRoot(container);
  return {
    render(view: MatchView, pane: Pane) {
      flushSync(() =>
        root.render(
          <MatchUI value={{ assets, players: view.players }}>
            {pane.name === "Modules" ? (
              <ModuleMarket view={view} />
            ) : (
              <FactionTabs
                view={view}
                group={pane.name === "Players" ? "players" : "sheet"}
                seat={pane.seat}
                choose={pane.choose}
              >
                {pane.name === "Players" ? (
                  <Players
                    key={pane.seat}
                    view={view}
                    player={view.players[pane.seat - 1]}
                  />
                ) : (
                  <TurnSheet
                    key={pane.seat}
                    view={view}
                    player={view.players[pane.seat - 1]}
                    choice={pane.choice}
                    diagnostics={pane.diagnostics}
                  />
                )}
              </FactionTabs>
            )}
          </MatchUI>,
        ),
      );
    },
    unmount() {
      root.unmount();
    },
  };
}
