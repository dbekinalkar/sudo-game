// @vitest-environment jsdom
import "@testing-library/jest-dom/vitest";
import { cleanup, render, screen, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, describe, expect, it, vi } from "vitest";
import { useState } from "react";
import { MatchUI } from "./components";
import type { MatchAssets } from "./components";
import { FactionTabs, Players, TurnSheet } from "./factions";
import type { MatchView } from "./view";

const assets: MatchAssets = {
  rules: {},
  factionClass: () => "faction-test",
  factionImage: () => "none",
  moduleImage: () => "none",
  serviceImage: () => "none",
  uiImage: () => "none",
  tokenImage: () => "none",
  factionTone: (name) => name.toLowerCase(),
  boardRules: {},
  operators: {},
  ownerName: (player) => player.faction,
  textParts: (text) => [text],
  toggleInfo: vi.fn(),
  suitIcons: {},
  suitClass: (suit) => "suit-" + suit.toLowerCase(),
  cardRule: () => undefined,
  cardFlavor: {},
  expansionHelp: {},
  expansionTurnPlans: {},
  factionNotes: {},
  managedServiceRules: {},
  profileAbilities: {},
  turnPlans: {
    Microsoft: [
      [[null, "Recruit"]],
      [["run", "March", "Optional", "Move processes."]],
      [[null, "Draw"]],
    ],
  },
};

const view: MatchView = {
  seat: 1,
  active: 1,
  phase: "Run",
  step: "run",
  nodes: [],
  players: [
    {
      seat: 1,
      faction: "Microsoft",
      score: 1,
      scoreRemoved: false,
      handCount: 2,
      effects: [],
    },
    {
      seat: 2,
      faction: "Virus",
      score: 0,
      scoreRemoved: false,
      handCount: 3,
      effects: [],
    },
  ],
  virusGarden: {
    hosts: [1, 0, 0],
    points: [1, 2, 3],
    targetSuit: "Compute",
    exposed: true,
  },
};

afterEach(cleanup);

describe("faction views", () => {
  it("identifies the selected faction, moves tabs with the keyboard, and displays its public state", async () => {
    function Browser() {
      const [seat, setSeat] = useState(1);
      return (
        <MatchUI value={{ assets, players: view.players }}>
          <FactionTabs view={view} group="players" seat={seat} choose={setSeat}>
            <Players view={view} player={view.players[seat - 1]} />
          </FactionTabs>
        </MatchUI>
      );
    }
    render(<Browser />);
    const microsoft = screen.getByRole("tab", { name: "Microsoft" });
    const virus = screen.getByRole("tab", { name: "Virus" });
    expect(microsoft).toHaveAttribute("aria-selected", "true");
    microsoft.focus();
    await userEvent.keyboard("{ArrowRight}");
    expect(virus).toHaveAttribute("aria-selected", "true");
    const panel = screen.getByRole("tabpanel", { name: "Virus" });
    expect(within(panel).getByText("Exposed")).toBeVisible();
    expect(within(panel).getByText("Cards in hand")).toBeVisible();
  });

  it("displays the Repo cards only in GNU's own view", () => {
    const gnu = { ...view.players[1], faction: "GNU", repoCount: 1 };
    const players = [view.players[0], gnu];
    const sources = [{ id: 3, name: "Kernel Interrupt", suit: "Root" }];
    const show = (seat: number) => (
      <MatchUI value={{ assets, players }}>
        <Players view={{ ...view, seat, players, sources }} player={gnu} />
      </MatchUI>
    );
    const { rerender } = render(show(2));
    expect(screen.getByRole("heading", { name: "GNU Repo" })).toBeVisible();
    expect(
      screen.getByRole("heading", { name: "Kernel Interrupt" }),
    ).toBeVisible();
    rerender(show(1));
    expect(screen.queryByRole("heading", { name: "GNU Repo" })).toBeNull();
    expect(screen.queryByText("Kernel Interrupt")).toBeNull();
    expect(screen.getByText("Source cards")).toBeVisible();
  });

  it("shows the current turn step and retains the Info trigger across updates", () => {
    const show = (active: number) => (
      <MatchUI value={{ assets, players: view.players }}>
        <TurnSheet
          view={{ ...view, active }}
          player={view.players[0]}
          diagnostics={false}
          choice={{ pending: false, choose() {} }}
        />
      </MatchUI>
    );
    const { rerender } = render(show(1));
    const info = screen.getByRole("button", { name: "Info: March" });
    expect(info.closest("li")).toHaveAttribute("aria-current", "step");
    info.focus();
    rerender(show(2));
    expect(info).toHaveFocus();
    expect(info.closest("li")).not.toHaveAttribute("aria-current");
  });
});
