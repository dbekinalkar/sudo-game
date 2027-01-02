import { useEffect, useRef } from "react";
import type { Meta, StoryObj } from "@storybook/react-vite";
import { expect, waitFor } from "storybook/test";
import type { ActionMenu, LegalChoices, MatchProjection } from "../protocol";
import type { createMatchScreen } from "../../site/match.mts";

interface SetupSnapshot {
  view: MatchProjection;
  menu: ActionMenu;
  draft: {
    command: string;
    choices: LegalChoices;
    next: Record<string, LegalChoices>;
  };
}

function DiscordMatch({
  snapshot,
  mountMatch,
}: {
  snapshot: SetupSnapshot;
  mountMatch: typeof createMatchScreen;
}) {
  const container = useRef<HTMLElement>(null);
  useEffect(() => {
    if (!container.current) return;
    const matchMenu = document.createElement("details");
    const matchNotice = document.createElement("details");
    matchMenu.hidden = matchNotice.hidden = true;
    const match = mountMatch(
      container.current,
      async () => false,
      {
        menu: async () => snapshot.menu,
        async query({ command, prefix = [] }) {
          const draft = snapshot.draft;
          const choices = prefix.length
            ? draft.next[JSON.stringify(prefix)]
            : draft.choices;
          if (command !== draft.command || !choices)
            throw new Error("This preview covers Microsoft setup.");
          return choices;
        },
      },
      { matchMenu, matchNotice },
    );
    match.update(snapshot.view, false);
    return () => match.dispose();
  }, [mountMatch, snapshot]);
  return (
    <div data-discord-activity="">
      <main ref={container} />
    </div>
  );
}

const meta = {
  title: "SUDO/Discord Activity",
  parameters: { layout: "fullscreen" },
  loaders: [
    async () => {
      const matchModule = "/site/match.mjs";
      const [response, { createMatchScreen: mountMatch }] = await Promise.all([
        fetch("/seeded/scenarios.json"),
        import(/* @vite-ignore */ matchModule),
      ]);
      if (!response.ok) throw new Error("Build the WASM story fixtures first.");
      const scenarios = await response.json();
      return { snapshot: scenarios["discord-campus-setup"], mountMatch };
    },
  ],
  render: (_, { loaded }) => (
    <DiscordMatch snapshot={loaded.snapshot} mountMatch={loaded.mountMatch} />
  ),
  async play({ canvas, canvasElement, userEvent }) {
    await canvas.findByRole("region", { name: "Scrollable map" });
    const showHand = canvas.queryByRole("button", { name: "Show hand" });
    if (showHand) {
      await expect(
        canvas.queryByRole("region", { name: "Your hand" }),
      ).toBeNull();
      await userEvent.click(showHand);
      await expect(
        await canvas.findByRole("region", { name: "Your hand" }),
      ).toBeVisible();
      await userEvent.click(canvas.getByRole("button", { name: "Hide hand" }));
      await canvas.findByRole("button", { name: "Show hand" });
      await expect(
        canvas.queryByRole("region", { name: "Your hand" }),
      ).toBeNull();
    }
    const target = () =>
      canvas.queryByRole("button", { name: /^A1 Compute.*legal target/ });
    const selected = () =>
      canvasElement.querySelector('.clearing[data-choice-state="selected"]');
    const setup = () =>
      canvas.queryByRole("button", { name: /^Place Microsoft$/ });
    await waitFor(() =>
      expect(selected() ?? target() ?? setup()).not.toBeNull(),
    );
    if (selected()) return;
    const setupButton = setup();
    if (!target() && setupButton) await userEvent.click(setupButton);
    const clearing = await canvas.findByRole("button", {
      name: /^A1 Compute.*legal target/,
    });
    await userEvent.click(clearing);
    await expect(clearing).toHaveAttribute("data-choice-state", "selected");
  },
} satisfies Meta;

export default meta;
type Story = StoryObj<typeof meta>;

function viewport(width: number, height: number) {
  return {
    parameters: {
      viewport: {
        options: {
          discord: {
            name: `${width} × ${height}`,
            styles: { width: `${width}px`, height: `${height}px` },
          },
        },
      },
    },
    globals: { viewport: { value: "discord", isRotated: false } },
  } satisfies Pick<Story, "parameters" | "globals">;
}

export const ScreenshotLayout: Story = {
  name: "Campus · 1448 × 540",
  ...viewport(1448, 540),
};
export const NarrowLayout: Story = {
  name: "Campus · 900 × 460",
  ...viewport(900, 460),
};
