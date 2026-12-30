import { useId, useRef } from "react";
import type { CSSProperties, ReactNode } from "react";
import { flushSync } from "react-dom";
import { createRoot } from "react-dom/client";

interface Player {
  seat: number;
  faction: string;
  profile?: string;
}

interface ModuleEntry {
  name: string;
  ready: boolean;
}

interface MatchView {
  players: Player[];
  moduleMarket?: { name: string; available: number; owners: number[] }[];
  worms?: ({
    modules: (ModuleEntry & { starting: boolean; damaged: boolean })[];
  } | null)[];
  swarm?: { command: string[]; capacity: string[] };
  bears?: { arsenal: ModuleEntry[] };
}

type TextPart =
  | string
  | { tag: "strong" | "span"; className: string; value: string };

interface MarketAssets {
  rules: Record<string, string>;
  factionClass: (player: Player) => string;
  factionImage: (seat: number, faction: string) => string;
  moduleImage: (name: string) => string;
  ownerName: (player: Player) => string;
  textParts: (text: string, players: Player[]) => TextPart[];
  toggleInfo: (trigger: HTMLButtonElement, popup: HTMLElement) => void;
}

interface Tile {
  key: string;
  name: string;
  location: string;
  owner?: Player;
  state?: "Ready" | "Exhausted" | "Damaged";
}

function marketTiles(view: MatchView) {
  const copies: Tile[] = [];
  const starters: Tile[] = [];
  for (const { name, available, owners } of view.moduleMarket ?? []) {
    for (let index = 0; index < available; index++)
      copies.push({
        key: `stock-${name}-${index}`,
        name,
        location: "Available to compile",
      });
    for (const [index, count] of owners.entries()) {
      for (let copy = 0; copy < count; copy++)
        copies.push({
          key: `compiled-${index}-${name}-${copy}`,
          name,
          owner: view.players[index],
          location: "Compiled",
        });
    }
  }
  for (const [index, player] of view.players.entries()) {
    for (const [slot, module] of (
      view.worms?.[index]?.modules ?? []
    ).entries()) {
      const group = module.starting ? starters : copies;
      group.push({
        key: `worm-${index}-${slot}-${module.name}`,
        name: module.name,
        owner: player,
        location: module.starting ? "Worm starting module" : "Worm modules",
        state: module.damaged
          ? "Damaged"
          : module.ready
            ? "Ready"
            : "Exhausted",
      });
    }
    if (player.faction === "AI Swarm" && view.swarm) {
      for (const [track, label] of [
        ["command", "Command rack"],
        ["capacity", "Capacity rack"],
      ] as const) {
        view.swarm[track].forEach((name, slot) =>
          copies.push({
            key: `swarm-${index}-${track}-${slot}-${name}`,
            name,
            owner: player,
            location: label,
          }),
        );
      }
    }
    if (player.faction === "Dancing Bears" && view.bears) {
      view.bears.arsenal.forEach(({ name, ready }, slot) =>
        copies.push({
          key: `arsenal-${index}-${slot}-${name}`,
          name,
          owner: player,
          location: "Arsenal",
          state: ready ? "Ready" : "Exhausted",
        }),
      );
    }
  }
  return { copies, starters };
}

function GameIcon({ image }: { image: string }) {
  return (
    <span
      className="game-icon"
      aria-hidden="true"
      style={{ "--icon-image": image } as CSSProperties}
    />
  );
}

function Info({
  title,
  toggle,
  children,
}: {
  title: string;
  toggle: MarketAssets["toggleInfo"];
  children: ReactNode;
}) {
  const id = useId();
  const trigger = useRef<HTMLButtonElement>(null);
  const popup = useRef<HTMLElement>(null);
  return (
    <span className="term-help">
      <button
        ref={trigger}
        type="button"
        className="term-help-trigger"
        aria-label={`Info: ${title}`}
        data-help={title}
        popoverTarget={id}
        onClick={(event) => {
          event.preventDefault();
          if (popup.current) toggle(event.currentTarget, popup.current);
        }}
      >
        i
      </button>
      <section
        id={id}
        ref={popup}
        className="term-popover"
        popover="auto"
        aria-label={title}
        onKeyDown={(event) => {
          if (event.key !== "Escape") return;
          event.preventDefault();
          event.currentTarget.hidePopover();
          trigger.current?.focus({ preventScroll: true });
        }}
      >
        <strong>{title}</strong>
        {children}
      </section>
    </span>
  );
}

function ModuleMarket({
  view,
  assets,
}: {
  view: MatchView;
  assets: MarketAssets;
}) {
  if (!view.moduleMarket) return null;
  const { copies, starters } = marketTiles(view);
  const text = (value: string) =>
    assets.textParts(value, view.players).map((part, index) => {
      if (typeof part === "string") return part;
      const Tag = part.tag;
      return (
        <Tag className={part.className} key={index}>
          {part.value}
        </Tag>
      );
    });
  const tiles = (items: Tile[]) => (
    <ul className="module-grid">
      {items.map(({ key, name, owner, location, state }) => (
        <li
          key={key}
          className={
            "module-tile" + (owner ? " " + assets.factionClass(owner) : "")
          }
          data-module={name}
          data-owner={owner?.faction}
        >
          <div className="module-tile-face">
            <GameIcon image={assets.moduleImage(name)} />
            <Info title={name} toggle={assets.toggleInfo}>
              <div>
                <p>{text(assets.rules[name] ?? "")}</p>
                <dl className="player-summary">
                  <dt>Owner</dt>
                  <dd>{text(owner ? assets.ownerName(owner) : "Unclaimed")}</dd>
                  <dt>Location</dt>
                  <dd>{text(location)}</dd>
                  {state && (
                    <>
                      <dt>State</dt>
                      <dd>{state}</dd>
                    </>
                  )}
                </dl>
              </div>
            </Info>
          </div>
          <span className="screen-reader">
            {text(name + " · " + (owner?.faction ?? location))}
          </span>
          {owner && (
            <GameIcon image={assets.factionImage(owner.seat, owner.faction)} />
          )}
        </li>
      ))}
    </ul>
  );
  return (
    <section className="panel">
      <h2>Modules</h2>
      {copies.length ? (
        tiles(copies)
      ) : (
        <p className="muted">No modules in play.</p>
      )}
      {starters.length > 0 && (
        <section>
          <h3>{text("Worm starting modules")}</h3>
          {tiles(starters)}
        </section>
      )}
    </section>
  );
}

export function mountModuleMarket(
  container: HTMLElement,
  assets: MarketAssets,
) {
  const root = createRoot(container);
  return {
    render(view: MatchView) {
      flushSync(() =>
        root.render(<ModuleMarket view={view} assets={assets} />),
      );
    },
    unmount() {
      root.unmount();
    },
  };
}
