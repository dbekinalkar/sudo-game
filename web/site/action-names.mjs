export function actionNames(view) {
  const names = new Set(
    view.commands.split(/\n|\s+\|\s+/).flatMap((fragment) => {
      const text = fragment.trim();
      const name = text.split(/\s+/)[0];
      if (text.includes(" with place-landmark ")) return ["place-landmark"];
      return /^[a-z][a-z-]*$/.test(name) && !["discard-pile"].includes(name)
        ? [name]
        : [];
    }),
  );
  if (view.active === view.seat && view.phase === "Run" && names.has("end")) {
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
  return [...names];
}
