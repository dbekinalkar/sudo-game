import { useLayoutEffect, useRef } from "react";
import type { CSSProperties } from "react";
import { Button, CardTile, Panel, Text, useMatchUI } from "./components";
import type { Card } from "./view";

export interface HandControls {
  cards: Card[];
  phone: boolean;
  index: number;
  keeping: boolean;
  kept: ReadonlySet<string>;
  canCompile: boolean;
  loadingActions: boolean;
  sending: boolean;
  focusCard: (index: number) => void;
  toggleKeep: (card: string) => void;
  confirmKeep: () => void;
  compile: (card: string) => void;
}

export function Hand({ controls }: { controls: HandControls }) {
  const { assets } = useMatchUI();
  const touchStart = useRef<number | undefined>(undefined);
  const { cards, phone, index, keeping, kept, sending } = controls;
  const indexOnPhone = Math.min(index, cards.length - 1);
  const count = cards.length - 1;
  const cardTile = (card: Card, measureOnly = false) => {
    const id = String(card.id);
    const chosen = kept.has(id);
    const canCompile =
      controls.canCompile && assets.cardRule(card)?.cost !== "—";
    return (
      <CardTile
        key={card.id}
        card={card}
        measureOnly={measureOnly}
        action={
          keeping ? (
            <Button
              id={measureOnly ? undefined : "keep-card-" + id}
              aria-pressed={chosen}
              data-choice-state={chosen ? "selected" : undefined}
              disabled={sending}
              onClick={() => controls.toggleKeep(id)}
            >
              <Text>{(chosen ? "Keeping " : "Keep ") + card.name}</Text>
            </Button>
          ) : canCompile ? (
            <Button
              data-choice-state="selectable"
              disabled={sending || controls.loadingActions}
              onClick={() => controls.compile(id)}
            >
              Check compile choices
            </Button>
          ) : null
        }
      />
    );
  };
  return (
    <Panel heading={keeping ? "Keep three starting cards" : "Your hand"}>
      {keeping && (
        <div className="keep-controls">
          <p role="status">{`${kept.size} of 3 selected`}</p>
          <Button
            className="primary"
            disabled={sending || kept.size !== 3}
            onClick={controls.confirmKeep}
          >
            Confirm starting hand
          </Button>
        </div>
      )}
      {!cards.length ? (
        <p>Your hand is empty.</p>
      ) : phone ? (
        <div
          className="phone-hand"
          id="phone-hand"
          tabIndex={0}
          style={{ "--stack-count": count } as CSSProperties}
          aria-label={`Card ${indexOnPhone + 1} of ${cards.length}`}
          onKeyDown={(event) => {
            if (!["ArrowLeft", "ArrowRight"].includes(event.key)) return;
            event.preventDefault();
            controls.focusCard(
              indexOnPhone + (event.key === "ArrowRight" ? 1 : -1),
            );
          }}
          onTouchStart={(event) => {
            touchStart.current = event.changedTouches[0].clientX;
          }}
          onTouchEnd={(event) => {
            if (touchStart.current === undefined) return;
            const shift = event.changedTouches[0].clientX - touchStart.current;
            touchStart.current = undefined;
            if (Math.abs(shift) > 45)
              controls.focusCard(indexOnPhone + (shift < 0 ? 1 : -1));
          }}
        >
          {Array.from({ length: count }, (_, offset) => {
            const index = (indexOnPhone + offset + 1) % cards.length;
            const card = cards[index];
            return (
              <Button
                key={card.id}
                className={"hand-neighbor " + assets.suitClass(card.suit)}
                style={
                  {
                    "--stack-offset": offset + 1,
                    zIndex: count - offset,
                  } as CSSProperties
                }
                aria-label={"View " + card.name}
                data-kept={kept.has(String(card.id)) ? "true" : undefined}
                title={card.name}
                onClick={() => controls.focusCard(index)}
              >
                <span className="hand-corner" aria-hidden="true">
                  {assets.suitIcons[card.suit] ?? "◇"}
                </span>
              </Button>
            );
          })}
          {/* Hidden cards also size the shared grid row. */}
          {cards.map((card, index) => cardTile(card, index !== indexOnPhone))}
        </div>
      ) : (
        <div className="card-grid">{cards.map((card) => cardTile(card))}</div>
      )}
    </Panel>
  );
}

export function TurnLog({ transcript }: { transcript: string }) {
  const groups: string[][] = [];
  for (const line of transcript.trim().split("\n").filter(Boolean)) {
    if (/began a turn\./.test(line) || !groups.length) groups.push([]);
    groups[groups.length - 1].push(line);
  }
  const initialTurn = groups[0]?.[0]?.includes("began a turn") ? 1 : 0;
  return (
    <Panel heading="Your log">
      {groups.length ? (
        groups.map((group, index) => (
          <details key={index} open={index === groups.length - 1}>
            <summary>
              <Text>
                {/began a turn\./.test(group[0])
                  ? `Turn ${index + initialTurn} · ${group[0]}`
                  : "Setup"}
              </Text>
            </summary>
            <ol className="log-list">
              {group.map((line, index) => (
                <li key={index}>
                  <Text>{line}</Text>
                </li>
              ))}
            </ol>
          </details>
        ))
      ) : (
        <p>No events yet.</p>
      )}
    </Panel>
  );
}

export function Help({
  rules,
  account,
}: {
  rules: Record<string, string>;
  account: HTMLElement;
}) {
  const root = useRef<HTMLElement>(null);
  useLayoutEffect(() => {
    // The account controls still serve the site header. Keep their existing
    // element in this slot until the site navigation moves to React.
    root.current?.firstElementChild?.after(account);
    return () => account.remove();
  }, [account]);
  return (
    <section ref={root} className="panel">
      <h2>Game reference</h2>
      <p>
        Choose an action to see its legal targets and payments. Use arrow keys
        to move between clearings, and Enter to select.
      </p>
      <dl>
        {Object.entries(rules)
          .slice(0, 9)
          .flatMap(([key, value]) => [
            <dt key={key}>
              <Text>{key}</Text>
            </dt>,
            <dd key={key + "-value"}>
              <Text>{value}</Text>
            </dd>,
          ])}
      </dl>
    </section>
  );
}
