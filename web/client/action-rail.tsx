import {
  Button,
  CardTile,
  Info,
  Panel,
  SuitBadge,
  Text,
  useMatchUI,
} from "./components";
import { TurnProgress } from "./match-header";
import { isProbePayment } from "./match-state";
import type { MatchHeaderProps } from "./match-header";
import type { ChoiceOption, LegalChoices } from "./protocol";
import type { Card } from "./view";

type Quote = { licenses: number; points: number };
type DraftCard = {
  faction: string;
  profile?: string;
  cells?: string[];
  locked?: boolean;
};

type HeaderView = MatchHeaderProps["view"];

interface ActionView extends HeaderView {
  revision: number;
  commands: string;
  hand: Card[];
  keepReady?: boolean[];
  draftOrder?: number[];
  draftSeat?: number;
  draft?: DraftCard[];
  draftPlacement?: DraftCard;
  wormCatalog?: { name: string; modules: string[] }[];
  landmarkSetup?: { seat: number; name: string };
  wormBattleRolls?: number[];
  battle?: { responder: number };
  interrupts?: unknown[];
  microsoftBuild?: Record<string, Quote>;
  victory?: string;
  winningCard?: string;
  coalition?: number;
}

interface Draft {
  command: string;
  prefix: string[];
  fixedOption?: string;
  labels: string[];
  choices?: LegalChoices;
  loading?: boolean;
  awsExtras?: ChoiceOption[];
  firstMove?: { revision: number; from: string; site: string; count: number };
}

type VisibleAction = { command: string; option?: string; legal: boolean };

export interface ActionControls {
  view: ActionView;
  draft?: Draft;
  notice?: string;
  abendPoints?: number;
  board: boolean;
  tab: string;
  actionKey: string;
  sending: boolean;
  loadingActions: boolean;
  actionsLoaded: boolean;
  canCompile: boolean;
  canPass: boolean;
  actions: VisibleAction[];
  keeping: boolean;
  diagnostics: boolean;
  aws?: { left: number; split: string };
  label: (command: string) => string;
  operationName: (option: string) => string;
  description: (
    command: string,
    localCompile: boolean,
    advance?: boolean,
  ) => string | undefined;
  optionInfo: (command: string, value?: string) => string | undefined;
  advance: (localCompile: boolean) => string;
  termInfo: (term: string) => string | undefined;
  selectHand: () => void;
  selectBoard: () => void;
  choose: (value: string) => void;
  confirm: () => void;
  cancel: () => void;
  back: () => void;
  activate: (action: VisibleAction, localCompile: boolean) => void;
  play: (command: string, args: string[]) => void;
}

const services: Record<string, string> = {
  license: "License Generator",
  server: "Build Server",
  update: "Deployment Server",
};
const serviceRoles: Record<string, string> = {
  license: "Produces licenses in Init",
  server: "Compiles cards in Run",
  update: "Recruits processes with Roll Out",
};
const draftTerms: Record<string, string> = {
  "Mainframe corner": "Mainframe",
  "Mainframe clearing": "Mainframe",
  "License Generator clearing": "License Generator",
  "Deployment Server clearing": "Deployment Server",
  "Host corner": "Infected Host",
};
const licenseCount = (count: number) =>
  count + (count === 1 ? " license" : " licenses");
const mapOption = (option: ChoiceOption) =>
  Boolean(option.site || option.anchor);

function ProfileInfo({
  profile,
  modules,
}: {
  profile: string;
  modules?: string[];
}) {
  const { assets } = useMatchUI();
  const rule = assets.profileAbilities[profile.toLowerCase()];
  if (!rule) return null;
  return (
    <Info title={rule[0]}>
      {modules ? (
        <div>
          <p>
            <Text>{rule[1]}</Text>
          </p>
          <p>{"Starting modules · " + modules.join(", ")}</p>
        </div>
      ) : (
        rule[1]
      )}
    </Info>
  );
}

function SetupProgress({
  view,
  name,
}: {
  view: ActionView;
  name: (seat: number) => string;
}) {
  if (view.landmarkSetup)
    return (
      <p>
        <Text>{name(view.landmarkSetup.seat)}</Text>
        {" · "}
        <Text>{view.landmarkSetup.name}</Text>
      </p>
    );
  if (view.keepReady)
    return (
      <section aria-label="Starting hands">
        <p>Keep three starting cards. Each hand stays private.</p>
        <ul>
          {view.players.map(({ seat }, index) => (
            <li key={seat}>
              <Text>
                {name(seat) +
                  (view.keepReady?.[index] ? " · Ready" : " · Choosing")}
              </Text>
            </li>
          ))}
        </ul>
      </section>
    );
  if (!view.draftOrder) return null;
  const cards = view.draftPlacement
    ? [view.draftPlacement]
    : (view.draft ?? []);
  return (
    <section aria-label="Advanced draft">
      <ol>
        {view.draftOrder.map((seat) => {
          const choosing = seat === view.draftSeat;
          const status = choosing
            ? view.draftPlacement
              ? "Placing"
              : "Choosing"
            : view.players[seat - 1].faction !== "Unassigned"
              ? "Placed"
              : "Waiting";
          return (
            <li key={seat} aria-current={choosing ? "step" : undefined}>
              <Text>{name(seat) + " · " + status}</Text>
            </li>
          );
        })}
      </ol>
      <ul>
        {cards.map(({ faction, profile, cells = [], locked }) => (
          <li key={faction + profile}>
            <Text>
              {[faction, profile, ...cells, locked ? "Locked" : null]
                .filter(Boolean)
                .join(" · ")}
            </Text>
            {profile && (
              <ProfileInfo
                profile={profile}
                modules={
                  view.wormCatalog?.find(({ name }) => name === profile)
                    ?.modules
                }
              />
            )}
          </li>
        ))}
      </ul>
    </section>
  );
}

function OperatorCards({
  view,
  options,
  controls,
}: {
  view: ActionView;
  options?: ChoiceOption[];
  controls: ActionControls;
}) {
  const { assets } = useMatchUI();
  const available = options
    ? new Set(options.map((option) => option.value))
    : null;
  return (
    <div className="operator-list">
      {Object.entries(assets.operators).map(([id, [jobs, effect]]) => {
        const title = id[0].toUpperCase() + id.slice(1);
        const legal = available?.has(id);
        const pending = controls.sending || controls.draft?.loading;
        return (
          <section className="operator-card" key={id}>
            <h3>
              {title}
              {view.ibm?.operator === id ? " · Current" : ""}
            </h3>
            <p className="muted">
              <Text>{"System jobs · " + jobs}</Text>
            </p>
            <p>
              <Text>{effect}</Text>
            </p>
            {available && (
              <Button
                data-next-option={legal && !pending ? id : undefined}
                data-choice-state={legal ? "selectable" : "unavailable"}
                disabled={pending || !legal}
                onClick={() => controls.choose(id)}
              >
                {legal ? "Choose " + title : "Unavailable"}
              </Button>
            )}
          </section>
        );
      })}
    </div>
  );
}

function DraftOptions({
  controls,
  draft,
}: {
  controls: ActionControls;
  draft: Draft;
}) {
  const { assets } = useMatchUI();
  return (
    <>
      {draft.choices?.options
        .filter((option) => !mapOption(option))
        .map((option) => {
          const service =
            draft.command === "build" && !draft.prefix.length
              ? services[option.value]
              : null;
          const quote = service
            ? controls.view.microsoftBuild?.[option.value]
            : null;
          const help = draft.prefix.length
            ? null
            : controls.optionInfo(draft.command, option.value);
          const choice = (
            <Button
              key={option.value}
              data-next-option={draft.loading ? undefined : option.value}
              data-choice-state="selectable"
              className={
                option.abend
                  ? "abend-option"
                  : option.suit
                    ? assets.suitClass(option.suit)
                    : undefined
              }
              disabled={controls.sending || draft.loading}
              aria-describedby={
                quote ? "build-quote-" + option.value : undefined
              }
              onClick={() => controls.choose(option.value)}
            >
              <Text>{service ?? option.label}</Text>
            </Button>
          );
          return service ? (
            <div className="build-service-choice" key={option.value}>
              <div className="decision-term">
                {choice}
                <Info title={service}>{assets.boardRules[service]}</Info>
              </div>
              {quote && (
                <small
                  id={"build-quote-" + option.value}
                >{`${licenseCount(quote.licenses)} · +${quote.points} VP`}</small>
              )}
              <small className="service-role">
                <Text>{serviceRoles[option.value]}</Text>
              </small>
            </div>
          ) : option.modules ? (
            <div className="decision-term" key={option.value}>
              {choice}
              <ProfileInfo profile={option.value} modules={option.modules} />
            </div>
          ) : help ? (
            <div className="decision-term" key={option.value}>
              {choice}
              <Info title={option.label}>{help}</Info>
            </div>
          ) : (
            choice
          );
        })}
    </>
  );
}

function DraftPanel({
  controls,
  draft,
  context,
  localCompile,
}: {
  controls: ActionControls;
  draft: Draft;
  context: React.ReactNode;
  localCompile: boolean;
}) {
  const { assets } = useMatchUI();
  const { view, notice, aws } = controls;
  const effect =
    controls.optionInfo(draft.command, draft.prefix[0]) ??
    controls.description(draft.command, localCompile);
  const advance =
    draft.command === "end" ? controls.advance(localCompile) : null;
  const advancement =
    advance && controls.description("end", localCompile, true);
  const answer = draft.choices;
  const handPayment = isProbePayment(draft);
  const term =
    draft.command === "setup-microsoft"
      ? ["Microsoft HQ", ...Object.values(services)][draft.prefix.length]
      : null;
  const buildTerm =
    draft.command === "build" ? services[draft.prefix[0]] : null;
  const buildQuote = buildTerm && view.microsoftBuild?.[draft.prefix[0]];
  const helpTerm = term ?? draftTerms[answer?.label ?? ""] ?? answer?.label;
  const card = view.hand.find((card) => String(card.id) === draft.prefix[0]);
  const label = draft.fixedOption
    ? controls.operationName(draft.fixedOption)
    : controls.label(draft.command);
  const operatorPrompt =
    (draft.command === "operator" && !draft.prefix.length) ||
    (draft.command === "setup-ibm" && draft.prefix.length === 1);
  const waiting = controls.sending || draft.loading;
  const heading = advance ?? label;
  const first = draft.firstMove;
  return (
    <section className="panel decision-grid">
      <div className="decision-content">
        <h2>
          <Text>{heading}</Text>
        </h2>
        {context}
        {aws && (
          <div className="build-quote">
            <p>{`${aws.left} extra processes left to place.`}</p>
            <p>{aws.split}</p>
          </div>
        )}
        {advancement && (
          <p>
            <Text>{advancement}</Text>
          </p>
        )}
        {effect &&
          draft.command !== "end" &&
          !(draft.command === "build" && !draft.prefix.length) && (
            <p className="muted">
              <Text>{effect}</Text>
            </p>
          )}
        {draft.prefix.length > 0 && (
          <p className="choice-trail">
            Selected
            {draft.labels.map((name, index) => (
              <span key={index} data-choice-state="selected">
                <Text>{name}</Text>
              </span>
            ))}
          </p>
        )}
        {card && ["compile", "interrupt", "use"].includes(draft.command) && (
          <CardTile card={card} />
        )}
        {view.response?.step === "Swift Strike" && view.wormBattleRolls && (
          <p>{"Battle roll · " + view.wormBattleRolls.join(" / ")}</p>
        )}
        {draft.loading && <p role="status">Finding legal choices…</p>}
        {notice && (
          <p role="status">
            <Text>{notice}</Text>
          </p>
        )}
        {Boolean(answer?.options.length) && (
          <div className="decision-term">
            <h3>
              <Text>{term ?? answer?.label ?? ""}</Text>
            </h3>
            {helpTerm && (
              <Info title={helpTerm}>{controls.termInfo(helpTerm)}</Info>
            )}
          </div>
        )}
        {buildTerm && buildQuote && (
          <div className="build-quote">
            <div className="decision-term">
              <strong>
                <Text>{`${buildTerm} · ${licenseCount(buildQuote.licenses)} · +${buildQuote.points} VP`}</Text>
              </strong>
              <Info title={buildTerm}>{assets.boardRules[buildTerm]}</Info>
            </div>
            {draft.prefix.length >= 2 && (
              <small>
                {`Licenses selected · ${draft.prefix.length - 2}/${buildQuote.licenses}.`}
                {draft.prefix.length - 2 < buildQuote.licenses
                  ? " Choose highlighted clearings in the connected network you rule."
                  : ""}
              </small>
            )}
          </div>
        )}
        {answer?.options.some(mapOption) && !draft.loading && (
          <p className="muted">
            {controls.board ? (
              "Choose a highlighted target on the board."
            ) : (
              <Button onClick={controls.selectBoard}>Return to board</Button>
            )}
          </p>
        )}
        {handPayment && controls.tab !== "Hand" && !draft.loading && (
          <Button onClick={controls.selectHand}>Choose from hand</Button>
        )}
        {first?.revision === view.revision && (
          <p className="march-preview">{`First move preview · ${first.from} → ${first.site} · ${first.count}`}</p>
        )}
        {["setup-ibm", "operator"].includes(draft.command) && (
          <OperatorCards
            view={view}
            controls={controls}
            options={operatorPrompt ? answer?.options : undefined}
          />
        )}
        <div
          className={
            "choice-row" +
            (draft.command === "submit" && card ? " job-choices" : "")
          }
        >
          {!operatorPrompt && !handPayment && (
            <DraftOptions controls={controls} draft={draft} />
          )}
        </div>
        {card && draft.command === "submit" && (
          <div className="job-card-preview">
            <SuitBadge suit={card.suit} />
            <strong>
              <Text>{card.name}</Text>
            </strong>
            <small>{assets.cardRule(card)?.type ?? "Card"}</small>
          </div>
        )}
        {answer &&
          !answer.complete &&
          !answer.options.length &&
          !draft.loading && <p>No legal choices in the current state.</p>}
      </div>
      <div className="action-footer">
        {answer?.complete && (
          <Button
            className={
              "primary " + assets.factionClass(view.players[view.seat - 1])
            }
            data-submit-choice={draft.loading ? undefined : ""}
            data-choice-state="selectable"
            disabled={waiting}
            onClick={controls.confirm}
          >
            <Text>
              {advance
                ? localCompile
                  ? "Start Run Jobs"
                  : advance
                : draft.command === "march"
                  ? draft.prefix.length === 3
                    ? "Confirm one move"
                    : "Confirm both moves"
                  : "Confirm " + (draft.command === "build" ? "build" : label)}
            </Text>
          </Button>
        )}
        {draft.prefix.length > Number(Boolean(draft.fixedOption)) && (
          <Button id="back-draft" disabled={waiting} onClick={controls.back}>
            {draft.awsExtras ? "Change homeland" : "Back"}
          </Button>
        )}
        <Button
          id="cancel-draft"
          disabled={controls.sending}
          onClick={controls.cancel}
        >
          Cancel
        </Button>
      </div>
    </section>
  );
}

function Decisions({ controls }: { controls: ActionControls }) {
  const { assets } = useMatchUI();
  const { view, draft, notice, abendPoints, keeping } = controls;
  const name = (seat: number) => {
    const player = view.players[seat - 1];
    return player?.faction && player.faction !== "Unassigned"
      ? assets.ownerName(player)
      : "Seat " + seat;
  };
  if (view.winner)
    return (
      <Panel heading="Match complete">
        <h3>
          <Text>{`${view.players[view.winner - 1].faction} wins · ${view.victory}`}</Text>
        </h3>
        {view.winningCard && (
          <p>
            <Text>{view.winningCard}</Text>
          </p>
        )}
        {Boolean(view.coalition) && (
          <p>
            <Text>{`${view.players[(view.coalition ?? 1) - 1].faction} shares the victory.`}</Text>
          </p>
        )}
        <a href="/">Return home</a>
      </Panel>
    );
  if (keeping)
    return (
      <Panel heading="Starting hand">
        <SetupProgress view={view} name={name} />
        {controls.tab !== "Hand" && (
          <Button onClick={controls.selectHand}>Choose starting cards</Button>
        )}
      </Panel>
    );
  const { response, battle } = view;
  const active = view.players[view.active - 1];
  const compileStep =
    view.phase === "Run" && view.step === "compile" && active.faction === "IBM";
  const localCompile = compileStep && view.seat === view.active && !response;
  const waiting = response && response.responder !== view.seat;
  const title = response
    ? battle ||
      ["Before the roll", "Battle effects", "Choose losses"].includes(
        response.step,
      )
      ? `Battle at ${response.node} · ${response.step}`
      : response.step + (response.node ? " at " + response.node : "")
    : view.commands.startsWith("Waiting")
      ? view.commands.replace(/seat (\d+)/i, (_, seat) => name(Number(seat)))
      : view.phase
        ? compileStep
          ? "Run · Compile"
          : view.phase + " actions"
        : "Setup";
  const job =
    response &&
    view.ibm?.running &&
    view.ibm.lastColumn &&
    active.faction === "IBM"
      ? `${view.ibm.lastColumn} job ${view.ibm.lastIndex} · ${name(response.responder)} responds`
      : null;
  const description =
    response && !job && !battle
      ? waiting
        ? `Waiting for ${name(response.responder)} to respond.`
        : "Your choice is required to continue."
      : battle && waiting && !job
        ? `Waiting for ${name(response.responder)}`
        : null;
  const context = (
    <>
      {abendPoints !== undefined && (
        <div className="abend-notice">
          <strong>
            <Text>SYSTEM ABEND</Text>
          </strong>
          <p>
            <Text>{`IBM lost ${abendPoints} VP. Queue cleared. A replacement operator is required.`}</Text>
          </p>
        </div>
      )}
      {description && (
        <p>
          <Text>{description}</Text>
        </p>
      )}
      {job && (
        <p className="queue-context">
          <Text>{job}</Text>
        </p>
      )}
      <SetupProgress view={view} name={name} />
    </>
  );
  if (draft)
    return (
      <DraftPanel
        controls={controls}
        draft={draft}
        context={context}
        localCompile={localCompile}
      />
    );
  return (
    <Panel heading={title}>
      {context}
      {localCompile && (
        <p>
          <Text>
            {controls.canCompile
              ? "Compile now, or pass to start Run Jobs."
              : controls.canPass
                ? "No card can be compiled with your ready Mainframes and current hand. Pass to start Run Jobs."
                : "Checking compile choices…"}
          </Text>
        </p>
      )}
      {battle?.responder === view.seat && !view.interrupts?.length && (
        <p className="muted">No matching Interrupt in your hand.</p>
      )}
      <div className="action-list">
        {controls.actions.map(({ command, option, legal }) => {
          const id = option ? command + "-" + option : command;
          const effect = option
            ? controls.optionInfo(command, option)
            : controls.description(command, localCompile);
          const showEffect =
            (!legal && !controls.loadingActions) || Boolean(effect);
          const exhausted =
            view.players[view.seat - 1].faction === "Microsoft" &&
            (view.actionsSpent ?? 0) >= (view.actionLimit ?? Infinity) &&
            ["march", "battle", "build", "issue", "roll-out"].includes(command);
          return (
            <Button
              key={id}
              data-open-action={command}
              data-open-option={option}
              data-choice-state={
                legal
                  ? "selectable"
                  : controls.actionsLoaded
                    ? "unavailable"
                    : undefined
              }
              disabled={controls.sending || controls.loadingActions || !legal}
              aria-labelledby={"action-name-" + id}
              aria-describedby={showEffect ? "action-effect-" + id : undefined}
              onClick={() =>
                controls.activate({ command, option, legal }, localCompile)
              }
            >
              <span className="action-text">
                <strong id={"action-name-" + id}>
                  <Text>
                    {command === "end"
                      ? controls.advance(localCompile)
                      : option
                        ? controls.operationName(option)
                        : controls.label(command)}
                  </Text>
                </strong>
                {showEffect && (
                  <small id={"action-effect-" + id}>
                    <Text>
                      {!legal && !controls.loadingActions
                        ? exhausted
                          ? "Action limit reached."
                          : "No legal choices right now."
                        : (effect ?? "")}
                    </Text>
                  </small>
                )}
              </span>
            </Button>
          );
        })}
      </div>
      {notice && (
        <p role="status">
          <Text>{notice}</Text>
        </p>
      )}
      {controls.diagnostics && (
        <details>
          <summary>Compound action</summary>
          <form
            onSubmit={(event) => {
              event.preventDefault();
              const [command, ...args] = String(
                new FormData(event.currentTarget).get("action") ?? "",
              )
                .trim()
                .split(/\s+/);
              if (command) controls.play(command, args);
            }}
          >
            <label>
              <span>Typed action</span>
              <input name="action" required />
            </label>
            <button>Submit action</button>
            <pre>
              <Text>{view.commands}</Text>
            </pre>
          </form>
        </details>
      )}
    </Panel>
  );
}

export function ActionRail({ controls }: { controls: ActionControls }) {
  return (
    <>
      <TurnProgress view={controls.view} />
      <div
        className="action-scroll"
        data-action-key={controls.actionKey}
        tabIndex={0}
        aria-label="Available actions"
      >
        <Decisions controls={controls} />
      </div>
    </>
  );
}
