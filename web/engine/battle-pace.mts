import { engineCall } from "./bridge.mts";
import type { MatchEngine } from "./bridge.mts";
import type { ChoiceView } from "./choice-view.mts";
import { legalActions } from "./choices.mts";

export function passEmptyInterrupts(engine: MatchEngine, seat: number, revision: number) {
  for (;;) {
    let view: ChoiceView = JSON.parse(engineCall(engine, "view", seat));
    const prompt = view.response;
    if (prompt?.step !== "Interrupt" && prompt?.step !== "Counter") return revision;
    if (view.seat !== prompt.responder)
      view = JSON.parse(engineCall(engine, "view", prompt.responder));

    const interrupts = view.hand.filter((card) => card.interrupt);
    const probe = (batch: string[]) =>
      engineCall(engine, "probe", prompt.responder, revision, batch.join("\n"));
    const actions = legalActions({ ...view, interrupts }, probe);
    if (actions.length !== 1 || actions[0] !== "pass") return revision;

    // A suit modifier can make an otherwise unusable Interrupt playable as Root.
    const effects = view.players[view.seat - 1].effects.filter(({ name }) =>
      name.endsWith(" Abstraction") || name === "Roaming",
    );
    const modified = effects.flatMap((effect) => interrupts
      .filter((card) => card.suit === effect.suit)
      .map((card) => `abstract ${effect.id} ${card.id} Root interrupt ${card.id}`));
    if (modified.length && probe(modified).includes("1")) return revision;

    const result: { error?: string } = JSON.parse(
      engineCall(engine, "action", prompt.responder, revision, "pass"),
    );
    if (result.error) throw new Error("Could not pass the battle response.");
    seat = prompt.responder;
    revision++;
  }
}
