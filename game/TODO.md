# SUDO development TODO

Work through one playable slice at a time. Check off a slice after its rule tests and relevant terminal checks pass. Record a link to the rule or test for any uncertain behavior.

The current target is a native TUI for two to four human players using the existing faction roster. Finish shared rules, setup, and multiplayer verification before enabling expansion factions. The [rulebook](../design/game/README.md) is the reference for setup, card effects, and faction interactions.

## 1. Campus and core rules

- [x] Seed the Base deck and implement private hands, player-specific logs, and deterministic undo, redo, and resubmission.
- [x] Run the same match in one terminal or through two connected CLI clients.
- [x] Add Campus movement and process battles with mandatory defender and counter response windows.
- [x] Add Campus service slots, starter services, node control, and scoring for service losses.
- [x] Compile Base-deck modules using eligible services, a finite market, and the shared score track.

## 2. First complete match

- [x] Implement interactive Standard Setup for Microsoft and IBM, including starting structures, reserves, and IBM's Operator and Job Queue.
- [x] Add Init, Run, and Sync, including action budgets, draws, and end-of-phase effects.
- [x] Implement Microsoft licenses, builds, recruitment, and System Restore.
  - [x] Implement Init licenses, Issue License, connected Build payments, Roll Out, and the private-hand System Restore prompt.
  - [x] Let Microsoft choose where limited Init licenses go.
  - [x] Handle battle losses of license and HQ tokens with the correct casualty choices.
- [x] Implement IBM's jobs, Mainframe Priority, System ABEND, and Sync scoring.
- [x] Implement the remaining Base effects and complete a match through victory in both CLI modes.
  - [x] Add typed Base effect costs, persistent play areas, and private Packet Sniffer inspection.
  - [x] Add phase-start windows and public after-roll battle effect windows.
  - [x] Resolve the three immediate Base effects and order System Restore after simultaneous losses.
  - [x] Verify the remaining persistent Base effects.
  - [x] Play a seeded Standard match to victory in the standalone and connected CLIs.

## 3. Native terminal interface

- [x] Add a TUI that shows the board, the current seat's game log, and available commands on one screen, including context-specific responses.
- [x] Verify the TUI through victory for local play and two connected clients, including private log and hand views. Keep the line-based CLI available for scripted checks.

## 4. Complete the current rulesets

- [x] Complete two-seat faction and deck support for the current roster, including GNU, Worm, and Virus interactions.
  - [x] Add GNU setup, a private Repo, Commit Code, and Distribute.
  - [x] Add Clean Install, Maintainers, GNU compilation, and Sync actions.
  - [x] Add Copyleft, Community Defense, and Distribution losses.
  - [x] Add Worm setup, off-grid movement, scanning, and the Subroutine market.
  - [x] Add Worm combat, module damage, and Hostile movement.
  - [x] Add Worm Aid, module management, and the three Base profile actions.
  - [x] Add Virus turns, Samples, and the shared discard Log.
  - [x] Add selectable Extensions and Automation card pools and the first set of Extensions effects.
  - [x] Resolve Zero-Day Exploit, Peer-to-Peer Exchange, Interrupt Handler, Data Broker, and Backbone Telemetry.
  - [x] Resolve Remote Code Execution, Virtual LAN, and Speculative Execution. Let the active seat order simultaneous Init effects.
  - [x] Resolve Process Fork and Package Theft during compilation.
  - [x] Resolve Access Control List and Process Hijacking, including System Restore after replacement.
  - [x] Resolve the three Automation Workers as extra actions with normal battle responses.
  - [x] Resolve Build Automation's free compile and public hand reveal.
  - [x] Resolve Aggressive Execution as a mandatory after-roll choice.
  - [x] Order and resolve Watchdog and Rapid Deployment before the dice roll.
  - [x] Resolve the Exception Handler interrupt and its mandatory counter window.
  - [x] Resolve Dynamic Linking with tracked exhaustion of compiled modules.
  - [x] Resolve Privilege Claim in two-seat games, where Monopoly cards are removed at setup.
  - [x] Resolve Crash Dumps after Storage Hub, System Restore, and other effects that keep losses out of supply.
  - [x] Resolve Batch Processing's end-of-Init move and battle.
  - [x] Resolve Retry Attack after battle responses and before the enclosing action continues.
  - [x] Resolve Follow-up Execution and Pipeline across compound actions.
  - [x] Resolve Remote Orchestration with the forced attacker retaining its choices during battle.
  - [x] Resolve Compute, Storage, and Network Abstraction. Verify once-per-turn suit conversion on eligible spends and reveals, including Interrupts and Root, and enforce the one-Abstraction limit.
  - [x] Resolve `sudo` as a rule override for one effect. Verify payment, eligible nodes, and the override's lifetime in compound actions.
- [x] Add variant map topology and the Standard placement path through Advanced Setup.
  - [x] Move rules and rendering onto the selected map and add Backbone.
  - [x] Add the remaining variant maps and their two-seat rules.
  - [x] Add Advanced Setup with Standard faction placement and private hand selection.
- [x] Add optional landmark setup and their two-seat effects.
- [x] Add durable match records, reconnectable player seats, and an explicit multiplayer undo policy.

## 5. Game setup and up to four players

- [x] Add a pre-match setup flow in the local TUI and multiplayer lobby.
  - [x] Configure the map, seed, Standard or Advanced Setup, faction matchup, and optional landmarks for a two-seat TUI or hosted match.
  - [x] Choose the Base, Extensions, or Automation deck during setup, before shuffling and dealing. Reuse the deck options available through launch flags. See [Advanced Setup A.2](../design/game/ADVANCED_SETUP.md#law-105).
  - [x] Persist the two-seat configuration for replay and reconnects.
  - [x] Show setup choices and seat readiness to players in the multiplayer lobby.
  - [x] Add a player count choice for two, three, or four seats. Configure faction assignments for Standard Setup or eligible factions for Advanced Setup. Display [Reach recommendations](../design/game/LAW.md#law-57) as guidance.
  - [x] Apply setup in rule order. Validate board and faction choices, seed seating and setup order, deal the correct deck and starting hand, and make each Advanced keep-three choice private. Store the player count, seat assignments, and setup choices in the match record. [Standard Setup](../design/game/LAW.md#law-49) · [Advanced Setup](../design/game/ADVANCED_SETUP.md)
    - [x] Validate Standard faction placement against the seat roster, open corners, and setup order.
    - [x] Create seeded three- and four-seat Standard matches in the engine. Verify private starting hands and replay the configured roster and placement order from a saved record.
  - [x] Implement the Advanced draft for three and four seats with the supported roster. Verify eligibility, the guaranteed militant card, a pool of one more card than players, the locked last insurgent, reverse-order selection with immediate setup, homeland distance fallback, Worm profile assignment, and the keep-three step after all picks. The two-seat draft depends on the first eligible expansion militant in section 7. [Draft rules](../design/game/ADVANCED_SETUP.md#law-119)
    - [x] Implement and test seeded pool creation, locked picks, Worm profiles, the reverse-order placement gate, and homeland distance fallback in the setup module.
- [x] Expand the shared rules and existing faction matchups.
  - [x] Separate seat identity, faction identity, and turn order. Track inventories, control strength, action limits, and response ownership for every seat. Verify Microsoft, IBM, GNU, Worm, and Virus when assigned to different seats.
  - [x] Carry an explicit defender through battle and its response windows. Preserve the existing two-player battle command.
  - [x] Make battles choose a defender explicitly. Keep bystanders out of the exchange and give each mandatory Interrupt, counter, and casualty prompt to the correct seat. Verify timing for GNU Copyleft, Microsoft System Restore, Virus Samples, and Worm Trust with multiple opponents. [Battle rules](../design/game/LAW.md#law-64)
    - [x] Verify that a targeted IBM battle at a node shared by three factions excludes the bystander and reproduces the same result after undo and resubmission.
    - [x] Verify independent Worm relationships and private Aid cards for two different recipients.
  - [x] Keep the 50-card two-player pools and use the complete 54-card pools at three and four seats. Implement available Monopoly cards, activation, alternate victory, Privilege Claim, Virus discard routing, and the four-player Worm coalition rule. Verify clockwise tiebreaks when multiple players reach 30 together. [Decks](../design/game/DECKS.md) · [Victory](../design/game/LAW.md#law-93) · [Worm coalitions](../design/game/LAW.md#law-229)
    - [x] Define and verify the 54-card pools while preserving two-seat card IDs and shuffle inputs.
    - [x] Verify that a spent Monopoly can be taken with a matching payment, routes through the Virus Log when present, and yields the same result after undo and resubmission.
- [x] Extend the native clients and authority to three and four seats.
  - [x] Show every seat's score, turn, and readiness. Keep the board, current seat's log, and eligible commands visible in the TUI. Keep the CLI usable for scripted checks.
  - [x] Claim and reconnect each seat independently. Verify that hands, private choices, and log entries stay scoped to their viewers in local and connected play, including after a restart during a pending response.
    - [x] Verify four reconnectable lobby seats from a configured Standard record. Restart during faction placement, a private keep-three choice, and a battle counter window.
  - [x] Verify seeded three- and four-player games through victory in local and connected TUIs. Include a points win and a Monopoly win, preserve the connected undo policy, and verify undo plus resubmission gives the same result in local play. Keep existing two-seat records readable and their regression tests passing.

## 6. Maps and landmarks at three and four seats

All six maps have two-seat implementations. Use the [map tables and diagrams](../design/game/MAPS.md) to verify the same topology and special rules with more seats. The [multiplayer map fixtures](tests/multiplayer_maps_test.cpp) cover the variants, landmark effects, and replay. The [roster and targeted battle fixtures](tests/setup_test.cpp) cover the Campus baseline.

- [x] **Campus.** Use the printed suits and ordinary links as the baseline for multi-seat placement, rule, and battles with a third faction present.
- [x] **Backbone.** Verify seeded variant suits and that backbones divide off-grid regions.
- [x] **Switchboard.** Verify backbone connections, off-grid adjacency, and Shuttle travel. Check the control requirement and the private draw for each seat whose pieces travel.
- [x] **Firewall.** Verify that closed links still bound off-grid regions, opening a link costs a card and scores once per turn, and Relay scoring uses the current seat's rule.
- [x] **Outage.** Test all eight legal overlay combinations for the 1–4-player board. Verify covered sites, open routes, off-grid boundaries, twelve suit markers, and four abandoned hosts. [Outage overlays and hosts](../design/game/MAPS.md#overlay-sites)
- [x] **Partition.** Verify that crossing links stay independent, the Barrier separates regions, and the Bridge does not. Check placement and movement on both sides.
- [x] **Landmarks.** Verify seeded setup and each owner's effects with three and four players. Cover relocation of preplaced Relay and Shuttle pieces, Hub suit and movement changes, Storage Hub choices after simultaneous losses, and explicit defender selection for Network Hub battles. [Landmark cards](../design/game/SUPPLEMENTS.md#landmarks)

## 7. Later faction content

Enable these factions after the shared rules and four-player milestone. Use the [faction data](../design/game/FACTIONS.md) and [Advanced Setup cards](../design/game/ADVANCED_SETUP.md#advanced-setup-cards). For each faction, verify Standard and Advanced placement, a full turn and a scoring path, interaction with existing factions, and any private state in both the TUI and saved replay.

- [x] **AWS.** Implement Private Cloud, Gateways, Data Centers, Billing Centers, Quotas, and the nine Managed Services. Verify deployment and service outages. [AWS rules](../design/game/LAW.md#law-562)
- [x] **AT&T.** Implement the public hand, Credits, Exchanges, Payments and Balance, and Data, Transit, and Lease. Verify control and piece ownership when other seats buy services. [AT&T rules](../design/game/LAW.md#law-519)
- [x] **Botnet.** Implement the human-played faction with eight live Payloads. Verify hidden Payload types, Probe's targeted disclosure, and DDoS, Lockout, Blackmail, and Phishing. [Botnet rules](../design/game/LAW.md#law-602)
- [x] **AI Swarm.** Implement the Orchestrator, GPU Clusters, Model Rack, Objectives, Loot, and seeded Overload rolls. Verify the choice to keep or score compiled modules. [AI Swarm rules](../design/game/LAW.md#law-485)
- [x] **Scale AI.** Implement Workflow and Starter Tasks, two-sided Labeling Centers, and Data Samples from extraction through Training Sets. Verify public sample type, private value, and compound Workflow actions. [Scale AI rules](../design/game/LAW.md#law-652)
- [x] **SpaceX.** Implement StarLink and StarShield, the Orbital suit, the 14 Orbital cards, and Constellation draw and discard routing. Verify Virus Log routing and changes to control, card matching, and compilation eligibility. [SpaceX rules](../design/game/LAW.md#law-1972)
- [x] **CrowdStrike.** Implement Detection and Prevention Endpoints, Reserves, Exception, and Audit. Verify third-party Intervene and hit order, including interactions with Worm and SpaceX. [CrowdStrike rules](../design/game/LAW.md#law-2007)
- [x] **Dancing Bears.** Implement Cell Profile selection and rotation, Operators, Arsenal, Persistence, and Assets. Verify off-grid movement, capture and release, and eligibility alongside Worm. [Dancing Bears rules](../design/game/LAW.md#law-2039)
- [x] Add the two-seat Advanced draft when the roster includes a third eligible militant. Verify the three-card pool without hirelings and the fallback to Standard Setup if a valid pool cannot be formed. [Draft eligibility](../design/game/ADVANCED_SETUP.md#law-2472)
- [x] Add the nine expansion [Worm Profiles](../design/game/LAW.md#law-100) by pack. Verify two independent Worms, shared hosts and Subroutines, and Standard and Advanced eligibility with Dancing Bears. [Worm fixtures](tests/worm_profiles_test.cpp)
- [x] Verify expansion interactions. Cover [SpaceX and CrowdStrike sharing a defense](tests/crowdstrike_test.cpp), [Virus's Log and the Constellation](tests/spacex_test.cpp), and [AT&T Transit and Lease on variant maps](tests/att_test.cpp).

## Deferred

- Defer bots and hirelings until their expanded rulesets are available.
- Defer browser play until after the native TUI and rules milestones.
- Defer five- and six-player play, including the uncovered Outage board and its three fixed Hubs, until the two-to-four-player milestone is complete. [Outage at 5+ players](../design/game/LAW.md#law-2154)
