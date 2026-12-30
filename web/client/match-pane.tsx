import { ActionRail } from "./action-rail";
import type { ActionControls } from "./action-rail";
import { flushSync } from "react-dom";
import { createRoot } from "react-dom/client";
import { Board } from "./board";
import type { BoardControls } from "./board";
import { MatchUI } from "./components";
import type { MatchAssets } from "./components";
import { FactionTabs, Players, TurnSheet } from "./factions";
import { MatchHeader } from "./match-header";
import type { MatchHeaderProps } from "./match-header";
import { Hand, Help, TurnLog } from "./match-views";
import type { HandControls } from "./match-views";
import { ModuleMarket } from "./module-market";
import type { MatchView, ModuleChoice } from "./view";

export type Pane =
  | { name: "Modules" }
  | { name: "Board"; controls: BoardControls }
  | { name: "Hand"; controls: HandControls }
  | { name: "Log"; transcript: string }
  | { name: "Help"; rules: Record<string, string>; account: HTMLElement }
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
            ) : pane.name === "Board" ? (
              <Board controls={pane.controls} />
            ) : pane.name === "Hand" ? (
              <Hand controls={pane.controls} />
            ) : pane.name === "Log" ? (
              <TurnLog transcript={pane.transcript} />
            ) : pane.name === "Help" ? (
              <Help rules={pane.rules} account={pane.account} />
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

export function mountMatchHeader(container: HTMLElement, assets: MatchAssets) {
  const root = createRoot(container);
  return {
    render(props: MatchHeaderProps) {
      flushSync(() =>
        root.render(
          <MatchUI value={{ assets, players: props.view.players }}>
            <MatchHeader {...props} />
          </MatchUI>,
        ),
      );
    },
    unmount() {
      root.unmount();
    },
  };
}

export function mountActionRail(container: HTMLElement, assets: MatchAssets) {
  const root = createRoot(container);
  return {
    render(controls: ActionControls) {
      flushSync(() =>
        root.render(
          <MatchUI value={{ assets, players: controls.view.players }}>
            <ActionRail controls={controls} />
          </MatchUI>,
        ),
      );
    },
    unmount() {
      root.unmount();
    },
  };
}
