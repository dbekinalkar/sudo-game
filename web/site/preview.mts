import type { MatchEngine } from "../engine/bridge.mts";

export function readPreview(engine: Pick<MatchEngine, "UTF8ToString" | "_sudo_preview">): unknown {
  return JSON.parse(engine.UTF8ToString(engine._sudo_preview()));
}
