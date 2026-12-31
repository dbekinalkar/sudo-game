import type { Action, ChoiceOption, LegalChoices } from "./protocol";

export const matchSections = [
  "Board",
  "Faction",
  "Hand",
  "Players",
  "Modules",
  "Log",
  "Help",
  "Actions",
] as const;
export type MatchSection = (typeof matchSections)[number];

type NavigationState = {
  tab: MatchSection;
  selected: string | null;
  phoneMenu: boolean;
};
type NavigationEvent =
  | { type: "tab"; tab: MatchSection; closeMenu?: boolean }
  | { type: "select"; site: string | null }
  | { type: "menu"; open: boolean };

export function reduceNavigation(
  state: NavigationState,
  event: NavigationEvent,
): NavigationState {
  switch (event.type) {
    case "tab":
      return {
        ...state,
        tab: event.tab,
        phoneMenu: event.closeMenu ? false : state.phoneMenu,
      };
    case "select":
      return { ...state, selected: event.site };
    case "menu":
      return { ...state, phoneMenu: event.open };
  }
}

export interface DraftPrefix {
  prefix: string[];
  labels: string[];
  sites: (string | null)[];
}

export function isProbePayment(draft?: { command: string; prefix: string[] }) {
  return draft?.command === "probe" && draft.prefix.length === 2;
}

type PrefixEvent =
  | { type: "add"; option: ChoiceOption; label?: string }
  | { type: "remove"; index: number }
  | { type: "trim"; size: number };

export function reducePrefix(
  draft: DraftPrefix,
  event: PrefixEvent,
): DraftPrefix {
  const { prefix, labels, sites } = draft;
  if (event.type === "add") {
    return {
      prefix: [...prefix, event.option.value],
      labels: [...labels, event.label ?? event.option.label],
      sites: [...sites, event.option.site ?? null],
    };
  }
  const keep = (_value: unknown, index: number) =>
    event.type === "trim" ? index < event.size : index !== event.index;
  return {
    prefix: prefix.filter(keep),
    labels: labels.filter(keep),
    sites: sites.filter(keep),
  };
}

export async function reconcileDraft(
  saved: readonly string[],
  query: (prefix: string[]) => Promise<LegalChoices>,
  current: () => boolean,
) {
  const prefix = [...saved];
  while (current()) {
    const reply = await query(prefix);
    if (!current()) return null;
    if (!prefix.length || reply.complete || reply.options.length)
      return { prefix, reply };
    prefix.pop();
  }
  return null;
}

type SubmissionEvent =
  | {
      type: "stage";
      command: string;
      args: string[];
      revision: number;
      generateId: () => string;
    }
  | { type: "settled"; id: string }
  | { type: "revision"; revision: number };

export function reduceSubmission(
  pending: Action | null,
  event: Extract<SubmissionEvent, { type: "stage" }>,
): Action;
export function reduceSubmission(
  pending: Action | null,
  event: SubmissionEvent,
): Action | null;
export function reduceSubmission(
  pending: Action | null,
  event: SubmissionEvent,
): Action | null {
  switch (event.type) {
    case "stage":
      if (
        pending &&
        pending.revision === event.revision &&
        pending.command === event.command &&
        pending.args.length === event.args.length &&
        pending.args.every((arg, index) => arg === event.args[index])
      )
        return pending;
      return {
        id: event.generateId(),
        command: event.command,
        args: [...event.args],
        revision: event.revision,
      };
    case "settled":
      return pending?.id === event.id ? null : pending;
    case "revision":
      return pending && pending.revision < event.revision ? null : pending;
  }
}
