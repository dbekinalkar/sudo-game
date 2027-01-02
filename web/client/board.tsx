import { useId, useLayoutEffect, useRef } from "react";
import type { CSSProperties } from "react";
import {
  Button,
  FactionIcon,
  GameIcon,
  Info,
  SuitBadge,
  Text,
  useMatchUI,
} from "./components";
import type { ChoiceOption, MatchProjection } from "./protocol";
import type { Card, MatchView } from "./view";

type Point = readonly [x: number, y: number];
type BoardLink = MatchProjection["links"][number];
type BoardSlot = { name: string; owner?: number; activated?: boolean };
type BoardToken = { name: string; faction: string; count: number };
interface Clearing {
  id: string;
  suit: string;
  ruler?: number;
  processes: number[];
  slots: (BoardSlot | null)[];
  landmarks: string[];
  tokens?: { name: string; faction: string }[];
  licenses: number;
  adopted: boolean;
  bricked: boolean;
}

interface BoardView extends MatchView {
  map: string;
  nodes: Clearing[];
  links: BoardLink[];
  regions: { id: string; adjacent: string[] }[];
  hand: Card[];
}

interface Landscape {
  points: Record<string, Point>;
  regions: [string, string[]][];
  special: Record<string, "bridge" | "barrier">;
}

interface RegionGraph extends HTMLDivElement {
  routeLinks?: BoardLink[];
}

export interface BoardControls {
  view: BoardView;
  landscapes: Record<string, Landscape>;
  draw: (canvas: HTMLCanvasElement, view: BoardView, layout: Landscape) => void;
  regionPosition: (layout: Landscape, id: string, boundary: string[]) => Point;
  selected: string | null;
  options: ChoiceOption[];
  list: boolean;
  pick: (id: string) => void;
  deselect: () => void;
  choose: (value: string) => void;
  choiceLabel?: string;
  pending: boolean;
  selectedSites: ReadonlySet<string> | null;
  offeredSites?: ReadonlySet<string>;
  activity?: { showHand: boolean; toggleHand: () => void };
  toggleList: () => void;
  openCard: (index: number, id: number) => void;
  phone: boolean;
  actionLabel: string;
  openActions: () => void;
  aws?: {
    extras: number;
    count: number;
    split: string;
    disabled: boolean;
    confirm: () => void;
  };
}

type ChoiceState = "selected" | "selectable" | "unavailable" | undefined;

function tokensIn(node: Clearing) {
  const tokens: BoardToken[] = [
    { name: "License token", faction: "Microsoft", count: node.licenses },
    { name: "Adoption token", faction: "GNU", count: Number(node.adopted) },
    { name: "Bricked clearing", faction: "Worm", count: Number(node.bricked) },
  ].filter(({ count }) => count);
  for (const { name, faction } of node.tokens ?? []) {
    const existing = tokens.find(
      (token) => token.name === name && token.faction === faction,
    );
    if (existing) existing.count++;
    else tokens.push({ name, faction, count: 1 });
  }
  return tokens;
}

function tokenLabel({ count, name }: BoardToken) {
  return count === 1 ? "1 " + name : count + " " + name + "s";
}

function mapPosition(point: Point, anchor = false) {
  const [x, y] = point;
  return {
    "--x": x + "%",
    "--y": y + "%",
    ...(anchor ? { "--anchor-side": x >= 50 ? -1 : 1 } : {}),
  } as CSSProperties;
}

function Inspector({
  view,
  layout,
  node,
  tokens,
}: {
  view: BoardView;
  layout: Landscape;
  node: Clearing;
  tokens: BoardToken[];
}) {
  const { assets } = useMatchUI();
  const ruler = node.ruler ? view.players[node.ruler - 1].faction : null;
  const routes = view.links
    .filter((link) => link.from === node.id || link.to === node.id)
    .map((link) => {
      const kind =
        link.kind === "backbone"
          ? link.kind
          : (layout.special[[link.from, link.to].sort().join("-")] ??
            link.kind);
      return `${link.from === node.id ? link.to : link.from} (${kind})`;
    });
  return (
    <div className="clearing-inspector">
      <p
        className={"inspector-selection " + assets.suitClass(node.suit)}
      >{`Node suit · ${node.suit}`}</p>
      <p>
        <Text>{ruler ? "Ruled by " + ruler : "Unruled"}</Text>
      </p>
      <ul className="compact-list">
        {node.processes.map((count, index) => {
          if (!count) return null;
          const player = view.players[index];
          return (
            <li key={player.seat} className={assets.factionClass(player)}>
              <FactionIcon player={player} />
              <Text>{` ${player.faction} · ${count} processes`}</Text>
            </li>
          );
        })}
      </ul>
      {view.players
        .filter((player) => player.pawn === node.id)
        .map((player) => (
          <p key={player.seat} className={assets.factionClass(player)}>
            <Text>{player.faction + " · " + player.profile}</Text>
          </p>
        ))}
      {tokens.length > 0 && (
        <>
          <h3>Tokens and markers</h3>
          <ul className="compact-list">
            {tokens.map((token) => (
              <li
                key={token.name + token.faction}
                className={"faction-" + assets.factionTone(token.faction)}
              >
                <GameIcon
                  image={assets.tokenImage(token.name, token.faction)}
                />
                <Text>{" " + tokenLabel(token)}</Text>
                {token.name === "Microsoft HQ token" && (
                  <Text>{" · " + assets.boardRules["Microsoft HQ"]}</Text>
                )}
              </li>
            ))}
          </ul>
        </>
      )}
      <h3>Expansion slots</h3>
      <ul className="compact-list">
        {node.slots.map((slot, index) => (
          <li key={index}>
            {slot ? (
              <details>
                <summary>
                  <GameIcon image={assets.serviceImage(slot.name)} />{" "}
                  <Text>{`${index + 1} · ${slot.name}${slot.owner ? " · " + view.players[slot.owner - 1].faction : ""}${slot.activated ? " · Activated" : ""}`}</Text>
                </summary>
                <p>
                  <Text>
                    {assets.boardRules[slot.name] ??
                      "See the faction reference."}
                  </Text>
                </p>
              </details>
            ) : (
              `${index + 1} · Open`
            )}
          </li>
        ))}
      </ul>
      {node.landmarks.map((name) => (
        <details key={name}>
          <summary>
            <Text>{name}</Text>
          </summary>
          <p>
            <Text>
              {assets.boardRules[name] ?? "See the landmark reference."}
            </Text>
          </p>
        </details>
      ))}
      <p className="muted">
        <Text>{"Routes · " + routes.join(", ")}</Text>
      </p>
    </div>
  );
}

function ClearingCell({
  view,
  layout,
  node,
  state,
  option,
  controls,
}: {
  view: BoardView;
  layout: Landscape;
  node: Clearing;
  state: ChoiceState;
  option?: ChoiceOption;
  controls: BoardControls;
}) {
  const { assets } = useMatchUI();
  const tokens = tokensIn(node);
  const occupiedSlots = node.slots.filter((slot) => slot !== null);
  const description = [
    node.id + " " + node.suit,
    node.ruler ? "ruled by seat " + node.ruler : "unruled",
    option
      ? "legal target"
      : state === "unavailable"
        ? "unavailable as a target"
        : null,
    `${occupiedSlots.length} of ${node.slots.length} expansion slots occupied`,
    ...occupiedSlots.map(({ name }) => name),
    tokens.length
      ? "Tokens include " + tokens.map(tokenLabel).join(", ")
      : null,
  ]
    .filter(Boolean)
    .join(", ");
  const ruler = node.ruler ? view.players[node.ruler - 1] : null;
  return (
    <div
      className="clearing-cell"
      style={controls.list ? undefined : mapPosition(layout.points[node.id])}
    >
      <Button
        className={`clearing ${assets.suitClass(node.suit)}${view.response?.node === node.id ? " response-site" : ""}${option ? " legal-site" : ""}`}
        data-node={node.id}
        data-next-option={controls.pending ? undefined : option?.value}
        data-choice-state={state}
        data-choice-available={state === "selected" && option ? "" : undefined}
        aria-pressed={controls.selected === node.id || state === "selected"}
        aria-label={description}
        onClick={() => controls.pick(node.id)}
      >
        <span className="clearing-head">
          <strong>{node.id}</strong>
          <span className="clearing-suit" title={node.suit}>
            {assets.suitIcons[node.suit] ?? "◇"}
          </span>
        </span>
        <span className="piece-row">
          {node.processes.map((count, index) => {
            if (!count) return null;
            const player = view.players[index];
            return (
              <span
                className={"piece-mark " + assets.factionClass(player)}
                key={player.seat}
                title={`${player.faction} · ${count} processes`}
              >
                <FactionIcon player={player} />
                <b>{count}</b>
              </span>
            );
          })}
          {view.players
            .filter((player) => player.pawn === node.id)
            .map((player) => (
              <span
                className={"piece-mark " + assets.factionClass(player)}
                key={"pawn-" + player.seat}
                title={player.faction + " · " + player.profile}
              >
                <FactionIcon player={player} />
              </span>
            ))}
        </span>
        <small>
          {ruler && (
            <span className={assets.factionClass(ruler)} title="Ruler">
              <FactionIcon player={ruler} />
            </span>
          )}
          <span className="expansion-slots">
            {node.slots.map((slot, index) => (
              <span
                key={index}
                className={
                  slot
                    ? "expansion-slot occupied-slot " +
                      (slot.owner
                        ? assets.factionClass(view.players[slot.owner - 1])
                        : "")
                    : "expansion-slot"
                }
                title={`Expansion slot ${index + 1} · ${slot?.name ?? "Open"}`}
              >
                {slot && <GameIcon image={assets.serviceImage(slot.name)} />}
              </span>
            ))}
          </span>
          {node.landmarks.length > 0 && (
            <span title={node.landmarks.join(", ")}> · ✦</span>
          )}
        </small>
        {tokens.length > 0 && (
          <span className="token-row">
            {tokens.map((token) => (
              <span
                className={
                  "token-mark faction-" + assets.factionTone(token.faction)
                }
                title={tokenLabel(token)}
                key={token.name + token.faction}
              >
                <GameIcon
                  image={assets.tokenImage(token.name, token.faction)}
                />
                {token.count > 1 && <b>{token.count}</b>}
              </span>
            ))}
          </span>
        )}
      </Button>
      <Info title={`Clearing ${node.id}`}>
        <Inspector view={view} layout={layout} node={node} tokens={tokens} />
      </Info>
    </div>
  );
}

const directions: Record<string, Point> = {
  ArrowLeft: [-1, 0],
  ArrowRight: [1, 0],
  ArrowUp: [0, -1],
  ArrowDown: [0, 1],
};

export function Board({ controls }: { controls: BoardControls }) {
  const { assets } = useMatchUI();
  const { view, options, list, draw, selected, aws, phone, activity } =
    controls;
  const scrollMap = Boolean(activity);
  const handId = useId();
  const layout = controls.landscapes[view.map.toLowerCase()];
  const graph = useRef<RegionGraph>(null);
  const canvas = useRef<HTMLCanvasElement>(null);
  const legal = new Map(
    options
      .filter((option) => option.site)
      .map((option) => [option.site, option]),
  );
  const anchored = options.filter((option) => option.anchor);
  const anchor = anchored[0]?.anchor;
  const choiceState = (id: string): ChoiceState =>
    controls.selectedSites?.has(id)
      ? "selected"
      : legal.has(id)
        ? "selectable"
        : controls.offeredSites?.has(id)
          ? "unavailable"
          : undefined;
  const coordinates = { ...layout.points };
  const offGrid = view.regions.filter(
    ({ id }) =>
      id === selected ||
      choiceState(id) ||
      view.players.some(({ pawn }) => pawn === id),
  );
  for (const region of offGrid) {
    const boundary =
      layout.regions.find(([id]) => id === region.id)?.[1] ?? region.adjacent;
    coordinates[region.id] = controls.regionPosition(
      layout,
      region.id,
      boundary,
    );
  }
  const regionTargets = offGrid.map(({ id }) => id).join(",");
  useLayoutEffect(() => {
    const target = graph.current;
    const surface = canvas.current;
    if (list || !target || !surface) return;
    target.routeLinks = view.links;
    const paint = () => draw(surface, view, layout);
    paint();
    const observer = new ResizeObserver(paint);
    if (scrollMap && target.parentElement) {
      observer.observe(target.parentElement);
      for (const node of target.querySelectorAll("[data-node]"))
        observer.observe(node);
    } else {
      observer.observe(target);
    }
    return () => observer.disconnect();
  }, [draw, layout, list, regionTargets, scrollMap, view]);

  const playable = new Set(view.nodes.map(({ id }) => id));
  const map = (
    <div
      ref={graph}
      className={list ? "clearing-list" : "network-map"}
      aria-label="Board clearings"
      onClick={(event) => {
        if (
          !(event.target as Element).closest(
            "button, .term-popover, .clearing-cell, .map-target-prompt",
          )
        )
          controls.deselect();
      }}
      onKeyDown={(event) => {
        const direction = directions[event.key];
        const id = (event.target as HTMLElement).dataset.node;
        const origin = id && coordinates[id];
        if (!direction || !origin) return;
        const next = [
          ...event.currentTarget.querySelectorAll<HTMLElement>("[data-node]"),
        ]
          .map((element) => {
            const [x, y] = coordinates[element.dataset.node ?? ""];
            const dx = x - origin[0],
              dy = y - origin[1];
            const forward = dx * direction[0] + dy * direction[1];
            const across = Math.abs(dx * direction[1] - dy * direction[0]);
            return {
              element,
              cost: forward > 0 ? forward + across * 2 : Infinity,
            };
          })
          .sort((a, b) => a.cost - b.cost)[0];
        if (!Number.isFinite(next?.cost)) return;
        event.preventDefault();
        next.element.focus();
      }}
    >
      {!list && <canvas ref={canvas} aria-hidden="true" />}
      {!list &&
        view.map.toLowerCase() === "outage" &&
        Object.entries(layout.points)
          .filter(([id]) => !playable.has(id))
          .map(([id, [x, y]]) => (
            <span
              key={id}
              className="covered-site"
              style={{ left: x + "%", top: y + "%" }}
            >
              {id + " covered"}
            </span>
          ))}
      {view.nodes.map((node) => (
        <ClearingCell
          key={node.id}
          view={view}
          layout={layout}
          node={node}
          state={choiceState(node.id)}
          option={legal.get(node.id)}
          controls={controls}
        />
      ))}
      {offGrid.map((region) => {
        const option = legal.get(region.id);
        const occupants = view.players.filter(({ pawn }) => pawn === region.id);
        const state = choiceState(region.id);
        return (
          <Button
            key={region.id}
            className={"region-target" + (option ? " legal-site" : "")}
            aria-label={`Off-grid region ${region.id}${occupants.map((player) => ", " + player.faction + " " + player.profile).join("")}${option ? ", legal target" : ""}`}
            aria-pressed={region.id === selected || state === "selected"}
            data-node={region.id}
            data-next-option={controls.pending ? undefined : option?.value}
            data-choice-state={state}
            data-choice-available={
              state === "selected" && option ? "" : undefined
            }
            style={list ? undefined : mapPosition(coordinates[region.id])}
            onClick={() => controls.pick(region.id)}
          >
            {region.id}
            {occupants.map((player) => (
              <span
                key={player.seat}
                className={assets.factionClass(player)}
                title={player.faction + " · " + player.profile}
              >
                <FactionIcon player={player} />
              </span>
            ))}
          </Button>
        );
      })}
      {anchor && coordinates[anchor] && (
        <section
          className="map-target-prompt"
          aria-label={controls.choiceLabel + " at " + anchor}
          style={list ? undefined : mapPosition(coordinates[anchor], true)}
        >
          <strong>
            <Text>{`${controls.choiceLabel} · ${anchor}`}</Text>
          </strong>
          {anchored.map((option) => (
            <Button
              key={option.value}
              data-next-option={controls.pending ? undefined : option.value}
              data-choice-state="selectable"
              disabled={controls.pending}
              onClick={() => controls.choose(option.value)}
            >
              <Text>{option.label}</Text>
            </Button>
          ))}
        </section>
      )}
    </div>
  );
  return (
    <>
      <div className="board-header">
        {phone && (
          <Button className="phone-actions-link" onClick={controls.openActions}>
            <Text>{controls.actionLabel}</Text>
          </Button>
        )}
        {aws && (
          <div className="keep-controls aws-map-selection">
            <p role="status">
              {aws.extras
                ? `${aws.count} of ${aws.extras} extra-process clearings selected. Tap or click a selected clearing to remove it.`
                : "The five processes divide evenly. Review the split and confirm."}
            </p>
            {phone && (
              <>
                <p>{aws.split}</p>
                <Button
                  className="primary"
                  onClick={aws.confirm}
                  disabled={aws.disabled}
                >
                  Confirm AWS placement
                </Button>
              </>
            )}
          </div>
        )}
        <header className="board-tools">
          <strong>{view.map}</strong>
          <div className="board-controls">
            {activity && (
              <Button
                className="compact-hand-toggle"
                aria-expanded={activity.showHand}
                aria-controls={handId}
                onClick={activity.toggleHand}
              >
                {activity.showHand ? "Hide hand" : "Show hand"}
              </Button>
            )}
            <Button id="board-mode" onClick={controls.toggleList}>
              {list ? "Show map" : "Show node list"}
            </Button>
            <Info title="Map key">
              <div>
                <div className="legend-suits">
                  {["Compute", "Storage", "Network", "Root", "Orbital"].map(
                    (suit) => (
                      <SuitBadge key={suit} suit={suit} />
                    ),
                  )}
                </div>
                <p>
                  Solid route · dashed closed · dotted backbone · teal bridge ·
                  banded barrier
                </p>
                <p className="map-piece-key">
                  <span className="expansion-slot" aria-hidden="true" />
                  {" Squares show expansion slots for buildings and hosts."}
                </p>
                <p className="map-piece-key">
                  <span className="token-mark">
                    <GameIcon
                      image={assets.tokenImage(
                        "Microsoft HQ token",
                        "Microsoft",
                      )}
                    />
                  </span>
                  {" Rounded markers show tokens beside the expansion slots."}
                </p>
                {view.regions.length > 0 && (
                  <ul className="compact-list">
                    {view.regions.map((region) => (
                      <li key={region.id}>
                        {region.id + " · " + region.adjacent.join(", ")}
                      </li>
                    ))}
                  </ul>
                )}
              </div>
            </Info>
          </div>
        </header>
      </div>
      {scrollMap && !list ? (
        <div
          className="map-viewport"
          role="region"
          aria-label="Scrollable map"
          tabIndex={0}
        >
          {map}
        </div>
      ) : (
        map
      )}
      <section
        id={activity ? handId : undefined}
        className="hand-peek"
        data-compact-hand={
          activity && !activity.showHand ? "hidden" : undefined
        }
        aria-label="Your hand"
      >
        <strong>{`Hand · ${view.hand.length}`}</strong>
        {view.hand.length ? (
          <div className="hand-peek-cards">
            {view.hand.map((card, index) => (
              <Button
                key={card.id}
                className="hand-peek-card"
                aria-label={`Open ${card.name} in Hand`}
                onClick={() => controls.openCard(index, card.id)}
              >
                <SuitBadge suit={card.suit} />
                <strong>
                  <Text>{card.name}</Text>
                </strong>
                <small>{assets.cardRule(card)?.type ?? "Card"}</small>
              </Button>
            ))}
          </div>
        ) : (
          <span className="muted">Empty</span>
        )}
      </section>
    </>
  );
}
