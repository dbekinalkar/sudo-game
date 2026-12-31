import { createContext, useContext, useId, useRef } from "react";
import type { ComponentPropsWithoutRef, CSSProperties, ReactNode } from "react";
import type { Card, CardRule, Player, TurnPlan } from "./view";

type TextPart =
  string | { tag: "strong" | "span"; className: string; value: string };

export interface MatchAssets {
  rules: Record<string, string>;
  factionClass: (player: Player) => string;
  factionImage: (seat: number, faction: string) => string;
  moduleImage: (name: string) => string;
  serviceImage: (name: string) => string;
  uiImage: (name: string) => string;
  tokenImage: (name: string, faction: string) => string;
  factionTone: (faction: string) => string;
  boardRules: Record<string, string>;
  operators: Record<string, [string, string]>;
  ownerName: (player: Player) => string;
  textParts: (text: string, players: Player[]) => TextPart[];
  toggleInfo: (trigger: HTMLButtonElement, popup: HTMLElement) => void;
  suitIcons: Record<string, string>;
  suitClass: (suit: string) => string;
  cardRule: (card: Card) => CardRule | undefined;
  cardFlavor: Record<string, string>;
  expansionHelp: Record<string, string>;
  expansionTurnPlans: Record<string, string[]>;
  factionNotes: Record<string, [string, string]>;
  managedServiceRules: Record<string, string>;
  profileAbilities: Record<string, [string, string]>;
  turnPlans: Record<string, TurnPlan>;
}

const MatchContext = createContext<{
  assets: MatchAssets;
  players: Player[];
} | null>(null);

export const MatchUI = MatchContext.Provider;

export function useMatchUI() {
  const value = useContext(MatchContext);
  if (!value) throw new Error("Match components need the match UI context.");
  return value;
}

export function Text({ children }: { children: string }) {
  const { assets, players } = useMatchUI();
  return assets.textParts(children, players).map((part, index) => {
    if (typeof part === "string") return part;
    const Tag = part.tag;
    return (
      <Tag className={part.className} key={index}>
        {part.value}
      </Tag>
    );
  });
}

export function GameIcon({ image }: { image: string }) {
  return (
    <span
      className="game-icon"
      aria-hidden="true"
      style={{ "--icon-image": image } as CSSProperties}
    />
  );
}

export function FactionIcon({ player }: { player: Player }) {
  const { assets } = useMatchUI();
  return <GameIcon image={assets.factionImage(player.seat, player.faction)} />;
}

export function SuitBadge({ suit }: { suit: string }) {
  const { assets } = useMatchUI();
  return (
    <span className={"suit-tag " + assets.suitClass(suit)}>
      {`${assets.suitIcons[suit] ?? "◇"} · ${suit}`}
    </span>
  );
}

export function Panel({
  heading,
  children,
}: {
  heading: ReactNode;
  children?: ReactNode;
}) {
  return (
    <section className="panel">
      <h2>{typeof heading === "string" ? <Text>{heading}</Text> : heading}</h2>
      {children}
    </section>
  );
}

export function Button(props: ComponentPropsWithoutRef<"button">) {
  return <button type="button" {...props} />;
}

export function Info({
  title,
  children,
}: {
  title: string;
  children?: ReactNode;
}) {
  const { assets } = useMatchUI();
  const id = useId();
  const trigger = useRef<HTMLButtonElement>(null);
  const popup = useRef<HTMLElement>(null);
  if (!children) return null;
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
          if (popup.current)
            assets.toggleInfo(event.currentTarget, popup.current);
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
        <strong>
          <Text>{title}</Text>
        </strong>
        {typeof children === "string" ? (
          <p>
            <Text>{children}</Text>
          </p>
        ) : (
          children
        )}
      </section>
    </span>
  );
}

export function StatusMark({
  name,
  children,
  className,
}: {
  name: string;
  children: ReactNode;
  className: string;
}) {
  return (
    <span className={className} role="img" aria-label={name} title={name}>
      {children}
    </span>
  );
}

function CompileCost({ cost }: { cost: string }) {
  const { assets } = useMatchUI();
  if (cost === "—") return "Not applicable";
  if (cost === "0" || cost.toLowerCase() === "free") return "Free";
  return cost.split(" + ").map((part, index) => {
    const [suit] = part.split(" ");
    return (
      <span className={assets.suitClass(suit)} key={index}>
        <span aria-hidden="true">{assets.suitIcons[suit] ?? "◇"}</span>
        {" " + part}
      </span>
    );
  });
}

export function CardTile({
  card,
  action,
  selectable,
  measureOnly = false,
}: {
  card: Card;
  action?: ReactNode;
  selectable?: boolean;
  measureOnly?: boolean;
}) {
  const { assets } = useMatchUI();
  const rule = assets.cardRule(card);
  return (
    <article
      className={"card-tile " + assets.suitClass(card.suit)}
      data-card={measureOnly ? undefined : card.id}
      data-choice-state={!measureOnly && selectable ? "selectable" : undefined}
      data-card-measure={measureOnly || undefined}
      inert={measureOnly || undefined}
      aria-hidden={measureOnly || undefined}
      tabIndex={measureOnly ? undefined : -1}
    >
      <SuitBadge suit={card.suit} />
      <h3>
        <Text>{card.name}</Text>
      </h3>
      {rule && (
        <dl className="card-facts">
          <dt>Type</dt>
          <dd>{rule.type}</dd>
          <dt>Compile cost</dt>
          <dd className="compile-cost">
            <CompileCost cost={rule.cost} />
          </dd>
        </dl>
      )}
      <p>
        <Text>
          {rule?.effect ?? "See its faction reference for timing and cost."}
        </Text>
      </p>
      {assets.cardFlavor[card.name] && (
        <p className="flavor">
          <Text>{assets.cardFlavor[card.name]}</Text>
        </p>
      )}
      {action}
    </article>
  );
}

export function ModuleTile({
  className = "",
  name,
  owner,
  state,
  children,
}: {
  className?: string;
  name: string;
  owner?: string;
  state?: string;
  children: ReactNode;
}) {
  return (
    <li
      className={"module-tile" + (className ? " " + className : "")}
      data-module={name}
      data-owner={owner}
      data-module-state={state}
    >
      {children}
    </li>
  );
}
