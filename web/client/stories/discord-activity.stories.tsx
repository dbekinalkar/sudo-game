import { useEffect, useRef } from "react";
import type { Meta, StoryObj } from "@storybook/react-vite";
import { expect, waitFor } from "storybook/test";
import type { ActionMenu, LegalChoices, MatchProjection } from "../protocol";
import type { createMatchScreen } from "../../site/match.mts";

interface SetupSnapshot {
  view: MatchProjection;
  menu: ActionMenu;
  draft?: {
    command: string;
    choices: LegalChoices;
    next: Record<string, LegalChoices>;
  };
}

function DiscordMatch({
  snapshot,
  mountMatch,
  collapsed,
}: {
  snapshot: SetupSnapshot;
  mountMatch: typeof createMatchScreen;
  collapsed: boolean;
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
            ? draft?.next[JSON.stringify(prefix)]
            : draft?.choices;
          if (command !== draft?.command || !choices)
            throw new Error("This preview covers Microsoft setup.");
          return choices;
        },
      },
      { matchMenu, matchNotice },
      container.current,
      ["Alex", "Casey", "Morgan", "Riley"],
    );
    match.update(snapshot.view, false);
    return () => match.dispose();
  }, [mountMatch, snapshot]);
  return (
    <div
      data-discord-activity=""
      data-discord-collapsed={collapsed ? "" : undefined}
    >
      <main ref={container} />
    </div>
  );
}

const meta = {
  title: "SUDO/Discord Activity",
  parameters: { layout: "fullscreen" },
  args: { collapsed: false },
  loaders: [
    async ({ args }) => {
      const matchModule = "/site/match.mjs";
      const [response, { createMatchScreen: mountMatch }] = await Promise.all([
        fetch("/seeded/scenarios.json"),
        import(/* @vite-ignore */ matchModule),
      ]);
      if (!response.ok) throw new Error("Build the WASM story fixtures first.");
      const scenarios = await response.json();
      const fixture = args.collapsed
        ? "interrupt-defender"
        : "discord-campus-setup";
      return { snapshot: scenarios[fixture], mountMatch };
    },
  ],
  render: ({ collapsed }, { loaded }) => (
    <DiscordMatch
      snapshot={loaded.snapshot}
      mountMatch={loaded.mountMatch}
      collapsed={collapsed}
    />
  ),
  async play({ args, canvas, canvasElement, userEvent }) {
    if (args.collapsed) {
      await expect(
        await canvas.findByRole("heading", { name: "SUDO" }),
      ).toBeVisible();
      await expect(
        canvas.getByRole("columnheader", { name: "VP" }),
      ).toBeVisible();
      await expect(canvas.getByText("Riley")).toBeVisible();
      return;
    }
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
} satisfies Meta<{ collapsed: boolean }>;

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
export const PictureInPicture: Story = {
  name: "Picture-in-picture · 400 × 225",
  args: { collapsed: true },
  ...viewport(400, 225),
};
