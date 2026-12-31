type ActionView = {
  commands: string;
  active: number;
  seat: number;
  phase?: string | null;
  response?: unknown;
  links: readonly { kind: string }[];
  nodes: readonly { landmarks: readonly string[] }[];
  players: readonly { faction: string }[];
  botnet?: unknown;
  spacex?: { constellation?: readonly unknown[] } | null;
  crowdstrike?: { reserves?: number } | null;
};

export function actionNames(view: ActionView) {
  const names = new Set(
    view.commands.split(/\n|\s+\|\s+/).flatMap((fragment) => {
      const text = fragment.trim();
      if (/: aws-service \d/.test(text)) return ["aws-service"];
      const name = text.split(/\s+/)[0];
      if (text.includes(" with place-landmark ")) return ["place-landmark"];
      return /^[a-z][a-z-]*$/.test(name) && !["discard-pile"].includes(name)
        ? [name]
        : [];
    }),
  );
  if (view.active === view.seat && view.phase === "Run" && !view.response) {
    if (view.links.some((e) => e.kind === "closed")) names.add("open-link");
    if (view.nodes.some((n) => n.landmarks.includes("Shuttle")))
      names.add("shuttle");
    for (const [name, key] of [
      ["Network Hub", "network-hub"],
      ["Peering Hub", "peering-hub"],
      ["Black Market", "black-market"],
    ])
      if (view.nodes.some((n) => n.landmarks.includes(name))) names.add(key);
  }
  if (view.active === view.seat && view.phase && !view.response) {
    if (view.botnet && view.phase === "Run") names.add("probe");
    if (view.spacex) {
      names.add("open-access");
      if (view.spacex.constellation?.length) {
        names.add("constellation");
        names.add("deck-draw");
      }
    }
    if (
      view.crowdstrike &&
      view.players[view.seat - 1]?.faction !== "CrowdStrike"
    )
      names.add("exception");
    if (
      view.crowdstrike?.reserves &&
      view.players[view.seat - 1]?.faction === "CrowdStrike"
    )
      names.add("crowd");
  }
  return [...names];
}
