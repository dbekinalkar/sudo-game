import type { ReactNode } from "react";
import {
  Button,
  GameIcon,
  Info,
  ModuleTile,
  StatusMark,
  useMatchUI,
} from "./components";

export function ModuleRack({
  name,
  tiles,
  slots = 0,
  className,
}: {
  name: string;
  tiles: ReactNode[];
  slots?: number;
  className?: string;
}) {
  return (
    <section>
      <h3>{name}</h3>
      <ul
        className={className ? `module-rack ${className}` : "module-rack"}
        aria-label={name}
        tabIndex={tiles.length ? 0 : undefined}
      >
        {tiles}
        {Array.from(
          { length: Math.max(0, slots - tiles.length) },
          (_, index) => (
            <li
              className="module-slot-empty"
              key={"empty-" + index}
              aria-label="Open slot"
            />
          ),
        )}
        {!tiles.length && !slots && <li className="muted">Empty</li>}
      </ul>
    </section>
  );
}

export function RackModule({
  name,
  ready,
  damaged = false,
  action,
}: {
  name: string;
  ready: boolean;
  damaged?: boolean;
  action?: { slot: number; pending?: boolean; choose: () => void };
}) {
  const { assets } = useMatchUI();
  const state = damaged ? "Damaged" : ready ? "Ready" : "Exhausted";
  const glyph = <GameIcon image={assets.moduleImage(name)} />;
  return (
    <ModuleTile name={name} className="rack-module" state={state.toLowerCase()}>
      <div className="module-tile-face">
        {action ? (
          <Button
            className="worm-module-action"
            aria-label={name + " · " + state}
            data-module-slot={action.slot}
            data-choice-state="selectable"
            disabled={action.pending}
            onClick={action.choose}
          >
            {glyph}
          </Button>
        ) : (
          <StatusMark className="module-symbol" name={name}>
            {glyph}
          </StatusMark>
        )}
        <Info title={name}>{assets.rules[name]}</Info>
      </div>
      <StatusMark className="module-status" name={state}>
        {damaged ? "!" : ready ? "✓" : "×"}
      </StatusMark>
    </ModuleTile>
  );
}
