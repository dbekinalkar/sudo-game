import { useEffect, useRef, useState } from "react";
import type { Meta, StoryObj } from "@storybook/react-vite";
import type { MatchProjection } from "../protocol";
import type { createMatchScreen } from "../../site/match.mts";
import { chatScoreboardSvg } from "../../site/chat-scoreboard.mts";

type Screen = ReturnType<typeof createMatchScreen>;

function CatchUp({
  mountMatch,
  frames,
}: {
  mountMatch: typeof createMatchScreen;
  frames: MatchProjection[];
}) {
  const container = useRef<HTMLElement>(null);
  const match = useRef<Screen>(null);
  const [playing, setPlaying] = useState(false);
  useEffect(() => {
    if (!container.current) return;
    const account = {
      matchMenu: document.createElement("details"),
      matchNotice: document.createElement("details"),
    };
    const screen = mountMatch(
      container.current,
      async () => false,
      {
        menu: async (revision) => ({
          revision,
          actions: [],
          spaceXOperations: [],
        }),
        query: async () => ({ revision: 0, options: [], complete: false }),
      },
      account,
    );
    screen.update(frames[0], false);
    match.current = screen;
    return () => screen.dispose();
  }, [mountMatch, frames]);
  return (
    <>
      <button
        disabled={playing}
        onClick={async () => {
          setPlaying(true);
          try {
            await match.current?.catchUp(frames.slice(0, -1), frames.at(-1)!);
          } finally {
            setPlaying(false);
          }
        }}
      >
        Replay missed setup
      </button>
      <main ref={container} />
    </>
  );
}

function ChatPreview() {
  const [later, setLater] = useState(false);
  const progress = later ? "Turn 5" : "Turn 4";
  const image = chatScoreboardSvg({
    progress,
    players: [
      { name: "Alex", faction: "Microsoft", score: 9 },
      { name: "Casey", faction: "IBM", score: later ? 12 : 10 },
      { name: "Morgan", faction: "GNU", score: 7 },
      { name: "Riley", faction: "Virus", score: 11 },
    ],
  });
  return (
    <section style={{ padding: 16, background: "#25272a", color: "#ecefea" }}>
      <p>
        <strong>SUDO</strong> · {progress}
        {later && <small> (edited)</small>}
      </p>
      <img
        width={400}
        height={225}
        alt={`SUDO scoreboard, ${progress}`}
        src={`data:image/svg+xml,${encodeURIComponent(image)}`}
      />
      <p>
        <button>Open match</button>
      </p>
      <p role="status">
        {later ? "@Alex, SUDO is waiting for your move." : ""}
      </p>
      <button disabled={later} onClick={() => setLater(true)}>
        Simulate next turn
      </button>
    </section>
  );
}

function ChatInvitationPreview() {
  const [joined, setJoined] = useState(false);
  return (
    <section style={{ padding: 16, background: "#25272a", color: "#ecefea" }}>
      <p>
        <strong>SUDO</strong> · Join the game
      </p>
      <button onClick={() => setJoined(true)}>Join SUDO</button>{" "}
      <a href="/rooms/example" onClick={(event) => event.preventDefault()}>
        Open in browser
      </a>
      <p role="status">{joined ? "Opened the SUDO Activity." : ""}</p>
    </section>
  );
}

const meta = {
  title: "SUDO/Discord async play",
  parameters: { layout: "fullscreen" },
} satisfies Meta;
export default meta;
type Story = StoryObj<typeof meta>;

export const MissedMoves: Story = {
  loaders: [
    async () => {
      const path = "/site/match.mjs";
      const [response, { createMatchScreen: mountMatch }] = await Promise.all([
        fetch("/seeded/scenarios.json"),
        import(/* @vite-ignore */ path),
      ]);
      const snapshots = await response.json();
      return {
        mountMatch,
        frames: [
          "discord-campus-setup",
          "discord-catch-up-placement",
          "discord-catch-up-current",
        ].map((key) => snapshots[key].view),
      };
    },
  ],
  render: (_, { loaded }) => (
    <CatchUp frames={loaded.frames} mountMatch={loaded.mountMatch} />
  ),
};

export const ChatScoreboard: Story = {
  render: () => <ChatPreview />,
};

export const ChatInvitation: Story = {
  render: () => <ChatInvitationPreview />,
};
