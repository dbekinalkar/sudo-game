# SUDO Implementation Design

This plan applies the [game framework](FRAMEWORK.md) to the [SUDO rulebook](../design/README.md). The native prototype implements seeded cards, Campus movement and service slots, battles with Interrupts, Base module compilation, scoring, projected logs, and history in local and two-client CLI modes. The first complete match target is a two-player Standard Setup game on Campus with the Base deck, Microsoft, and IBM. The near-term playable client is a native TUI that shows the board, the current seat’s log, and available commands together. The line-based CLI remains available for scripting and tests. Those factions meet the recommended two-player Reach of 17 and exercise both flexible actions and a fixed job queue. [Standard Setup and Reach](../design/LAW.md#law-95)

## How the rules become software

| Design input | Software component | Data and behavior |
| --- | --- | --- |
| [Law](../design/LAW.md) | `SudoRules` | Resolves commands using shared placement, movement, compilation, battle, and scoring procedures. Runs faction, card, map, and landmark effects at the rule-defined points in those procedures. |
| [Maps](../design/MAPS.md) | `MapDefinition` and `BoardState` | Definitions hold sites, links, spans, slots, regions, corner pairs, and drawing coordinates. Match state holds suit assignments, occupants, closed links, and overlays. |
| [Decks](../design/DECKS.md) | `CardCatalog` and `CardZones` | Catalog entries hold suit, cost, type, copies, and effect ID. Match card instances have stable IDs and move between ordered piles, hands, and other zones. |
| [Components](../design/COMPONENTS.md) | `PieceCatalog` and `PieceState` | Definitions specify finite inventories, piece categories, faces, and dice tables. Instances have a location and applicable face or readiness state. Module origin distinguishes market, R, and S supplies. |
| [Factions](../design/FACTIONS.md) and [Law §§6–18](../design/LAW.md#law-436) | `FactionDefinition` and typed faction state | Definitions hold track values, cards, and profiles. Each seat holds a faction instance with its own mutable resources, counters, and procedures. A second Worm uses a separate instance of the same faction. |
| [Standard Setup](../design/LAW.md#law-49) and [Advanced Setup](../design/ADVANCED_SETUP.md) | `SetupState` | Drives seeded setup and prompts for choices such as placement, draft picks, profiles, and retained cards. |
| [Supplements](../design/SUPPLEMENTS.md) | Landmark and hireling rule handlers | Landmarks modify existing queries or schedule effects. Hirelings add their own pieces and action permissions, with control tracked separately. Enable each option when its rules and content are complete. |

Start with typed, versioned C++ definitions and explicit handlers keyed by effect ID. Use the Markdown tables as the authoring reference and maintain rule references next to definitions or tests. Validate counts, references, and registered handlers at the content boundary. Keep artwork and coordinates available to rendering, while the simulation uses explicit topology. Keep headers beside their implementations under `game/src/`.

## Ownership and dependencies

```mermaid
flowchart LR
    Host["Native, WASM, or remote host"] -->|"Actor, revision, typed command"| Session["MatchSession"]
    Session -->|"Candidate frame"| Rules["SudoRules"]
    Catalog["Versioned SUDO content"] --> Rules
    Rules --> Board["Board and pieces"]
    Rules --> Cards["Cards and zones"]
    Rules --> Flow["Setup, turn, and action resolution"]
    Rules --> Factions["Faction and supplement effects"]
    Rules --> Score["Score and victory"]
    Rules -->|"Validated state, events, and RNG position"| Session
    Session --> History["History frames"]
    Session -->|"Projection for authorized viewer"| Host
```

The session owns history and the random stream position. `SudoGameState` holds the board, pieces, card zones, per-seat state, score, and the active setup or turn procedure. Store each piece and card in one authoritative location. Derive values such as open slots, face-up sets, hand size, effective node suits, and node control from that state. Keep the content version in saved match configuration so replay loads the same definitions and handlers.

### Board, pieces, and cards

- **Separate topology queries.** Keep physical link segments, backbone traversal, node-to-region incidence, and region adjacency distinct. Movement queries take a participant and action context so normal adjacency, permissions, and exceptions can compose. Firewall's closed links still bound regions. Outage's covered sites become junctions whose open segments remain individually addressable. Switchboard's backbone connectivity and shoreline adjacency are separate. Partition's crossings keep independent endpoints, and the Barrier and Bridge affect regions differently. [Map rules](../design/LAW.md#law-99)
- **Centralize suit and control queries.** Separate printed suit, effective node suits, card matching, and compilation eligibility. A StarLink station adds Orbital and StarShield replaces the node suit under its rule. Virus checks an Infected Host's printed suit for activation eligibility and its node's current suits for payment. Resolve base control, IBM's tie rule, and Virus's explicit override in a single query that can also account for hirelings. [Control](../design/LAW.md#law-23) · [Virus](../design/LAW.md#law-302) · [SpaceX](../design/LAW.md#law-1967)
- **Use shared inventory operations.** Implement place, move, remove, replace, and flip with explicit source and destination rules. Validate both halves of a replacement together, preserve faction ownership when control changes, and distinguish acting player, acting faction or hireling, and contributor when resolving effects. Apply simultaneous removals as one batch before checking removal triggers. Use placement limits for supplies and tracks as well as board slots. [Pieces](../design/LAW.md#law-18) · [Glossary](../design/LAW.md#law-2534)
- **Route every card transfer through one procedure.** Pass a reason such as spend, discard, reveal, or set aside. Ordinary discards, available Monopoly cards, Virus's Log, and SpaceX's Constellation each have distinct routing. Resolve reshuffles and draws through the same procedure. A SpaceX setup step adds the Orbital cards at its prescribed point, with Global Coverage removed for two players. [Cards](../design/LAW.md#law-19) · [Monopolies](../design/LAW.md#law-26) · [Virus's Log](../design/LAW.md#law-313) · [Constellation](../design/LAW.md#law-1987)

### Setup, actions, and timing

1. **Set up a match.** Load the map, deck, seats, and enabled content. Build the initial frame from the configured inputs, use the seeded stream for setup randomness, and resolve interactive setup through normal commands. Store a setup step and designated chooser in the frame. Standard Setup deals three cards, with two-player Monopoly filtering. Advanced Setup adds variant suit assignment, landmark placement, the draft restrictions and homeland rules, and a private keep-three choice from five cards. Apply faction setup steps in order and run deferred steps where instructed. Treat Reach as guidance and enforce actual eligibility rules separately. [Standard Setup](../design/LAW.md#law-49) · [Advanced Setup](../design/ADVANCED_SETUP.md)
2. **Run a turn.** Track Init, Run, and Sync, their start and end windows, the faction's current step, and usage limits such as once per Run. Store a typed continuation for a compound action or nested effect, including any pending response and its authorized chooser. Resume it once the response is accepted. Open an interrupt window only where the active rule explicitly permits one. When the Law leaves the order of simultaneous effects or the chooser unclear, prompt the active player. [Precedence and timing](../design/LAW.md#law-14)
3. **Resolve shared actions.** A faction authorizes an action in a specific window. The shared operation checks costs, targets, and limits, then applies effects to the candidate frame. Use explicit modifier points for suit matching, movement permission, hand transfers, rolled and extra hits, and scoring. For example, compile checks cost icons against distinct eligible pieces and their activation status, then routes the card to its effect or play area and applies any module or score changes. [Key actions](../design/LAW.md#law-94)
4. **Score and finish.** Collect point changes that the rules say are simultaneous, apply them as one batch, and check for 30 points and the clockwise tiebreak immediately. Track an activated Monopoly as a change of victory condition and check it at the start of Init. Once a winner is committed, the session can still navigate history. Normal gameplay commands resume only from a frame in which the match is active. [Victory](../design/LAW.md#law-93)

**Example battle.** The attacker submits a battle at a node. The battle continuation offers the defender an interrupt window regardless of their hand. A played Interrupt offers the attacker a counter window under the same rule. If the battle continues through the before-roll effects, draw two independent D4 results through the match random stream. Resolve after-roll effects, hit caps and allocation, removal triggers, and points in rule order. Each accepted answer commits a resumable frame. Undo restores the prior random position. Redo restores the recorded result, and submitting the same answer after undo reproduces it on the new branch. GNU's alternate dice allocation or CrowdStrike's added defending processes each modify their relevant step in this same procedure. [Battle](../design/LAW.md#law-64) · [Dice](../design/COMPONENTS.md#dice-outcomes)

### Faction and optional component interactions

Each listed subsystem owns its own typed state and action rules. It requests shared operations for effects on the board, cards, or scoring. The rules dispatcher selects handlers from the active content and current action context.

| Faction | State and interactions the framework must support |
| --- | --- |
| Microsoft | HQ, licenses, and three service tracks. The HQ constrains placement, licenses are spent across connected ruled nodes, and System Restore redirects removed Microsoft processes through a response window. |
| IBM | Mainframes, System Operator, and ordered JCL columns. Run resumes job by job. A blocked job suspends the normal sequence for System ABEND and operator replacement. |
| GNU | Adoption, Distributions, Maintainers, and the owner-visible Repo. Copyleft opens a card choice or a targeted hand disclosure after another player's eligible move or removal. |
| Worm | Pawn, selected Profile, module inventory and damage, Trust per opponent, and the shared Subroutine market. Hop uses region relations. Scanning opens a private choice when a host has two modules. Alliances influence participation and battle. |
| Virus | Infected Host tracks, Log, Samples, and Target or Exposed state. Global card routing and the Log feed Init. Host ownership, current node suits, and Root exceptions affect actions. |
| AT&T | Exchanges, prices, public hand, Payments and Balance. Data, Transit, and Lease let another seat initiate a service and require the action context to distinguish controller from piece owner. |
| AWS | Private Cloud, Gateways, service tiers and Quotas. Deployment crosses between off-board and map zones. Managed Services grant effects while online and react to lost infrastructure. |
| Botnet | Live Payloads with public location and concealed type until the rule reveals it. Probe uses targeted disclosure and a conditional transfer or removal. |
| AI Swarm | Orchestrator, Model Rack, Objectives, and Overload tokens. The current Objective can alter step order or add an effect. Cascade and Throughput use the seeded die. |
| Scale AI | Workflow columns, Labeling Center faces, Data Samples, and Training Sets. Extraction uses region adjacency, carrying uses movement, and curation scores the sample value and completed sets. |
| SpaceX | Ground station mode, Orbital cards, and Constellation. Mode changes alter node suits, backbone travel is actor-specific, and defense can add third-party processes. |
| CrowdStrike | Detection and Prevention Endpoints and Reserves. Prevention restricts operations at a node. Intervene contributes pieces to another defender's battle with its own hit order. |
| Dancing Bears | Three Cells with profiles, shared Arsenal, Persistence, and captured Assets. Turns rotate the active Cell. Reset can open a choice for the enemy whose Assets are held. |

**Landmarks** reuse those same rule points. Relay Tower scores at end of Sync, Shuttle travel supplies a move with its own control requirement, and Hubs add suits and abilities. **Hirelings** need controller and turn-count state, independent pieces, and the control-roll and handoff procedure. Their controller may receive control for ruling while retaining separate pieces and action effects. The promoted Open Source Crew is a useful integration fixture. The full selectable hireling set, bot behavior, and draft optional Relay Tower placement need their outstanding design details before release. [Landmarks and status](../design/SUPPLEMENTS.md) · [Hireling control](../design/LAW.md#law-101)

## Player views and replay

Project fields and events for the authorized viewer after each commit, undo, or redo. Ordinary hands show identities to the owner and counts to others, while AT&T's hand is public. The shared deck order stays with the authority. Face-down Payload locations may be public while their type is visible to Botnet. Scale AI samples expose type while concealing value until the rules reveal it. Model private `Show` and public `Reveal` as distinct operations with distinct audiences. Apply the same visibility rules to decision prompts, target IDs, errors, and event history. [Public and private information](../design/LAW.md#law-15) · [Reveal and Show](../design/LAW.md#law-2559) · [Component faces](../design/COMPONENTS.md#information-shown-on-pieces)

Each frame includes the active procedure, pending choice, visibility state, and RNG position. Use stable ordering for deterministic setup and resolution, and record any player-selected order as a command. Project the current frame after history navigation. Keep full replay data with the authority, especially for a remote browser match. Host policy governs rewinds that would expose previously hidden outcomes. [Framework replay and authority](FRAMEWORK.md#deterministic-setup-and-replay)

## Delivery order and acceptance checks

| Slice | Deliverable and acceptance check |
| --- | --- |
| **1. Framework and content foundation** | Implement the framework's card-draw fixture, then load Campus, Base card definitions, and finite inventories. Compare a fixed seed and command stream between native and WASM. Validate the three 54-card deck lists, 14 Orbital cards, board references, and piece and card conservation for every fixture. |
| **2. First complete match** | Support Campus with Microsoft and IBM, all Base card effects, Standard Setup choices, turn procedures, shared actions, and victory. Replay a full two-player match. Exercise undo and redo during IBM's queue and a battle, and verify that each seat's view reveals only its permitted state. |
| **3. Ruleset expansion** | Add deck handlers, factions, and maps with interaction tests. Prioritize GNU Copyleft after a move, Virus Log with Orbital discard routing, Outage junction traversal, and SpaceX with CrowdStrike contributing to the same defense. Enable Advanced Setup once its eligible configurations have complete handlers. |
| **4. Native terminal interface** | Present the board, seat-specific log, and available commands together. Use the existing authority for standalone and connected play. |
| **5. Optional content and future clients** | Enable implemented landmarks and complete hireling sets as their rules are ready. Add bot procedures when the rulebook specifies their setup, priorities, and turns. Defer browser play until after the native milestones. |

Record unresolved adjudications against the affected content before enabling it. For example, the deck rules describe rebuilding from discards but give no explicit result for a draw with all eligible piles empty. Confirm the result before adding a replay fixture for that case. [Deck rules](../design/LAW.md#law-19)
