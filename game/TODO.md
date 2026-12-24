# SUDO development TODO

Work through one playable slice at a time. Check off a slice after its rule tests and relevant terminal checks pass. Record a link to the rule or test for any uncertain behavior.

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

## 4. Expand the rules and clients

- [ ] Add faction and deck support in verified batches, starting with GNU and the Repo, then Worm and Virus interactions.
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
  - [ ] Resolve Compute, Storage, and Network Abstraction and the `sudo` rule override.
- [ ] Add variant map topology and Advanced Setup, including drafting and private starting-hand choices.
  - [x] Move rules and rendering onto the selected map and add Backbone.
  - [x] Add the remaining variant maps and their two-seat rules.
  - [x] Add Advanced Setup with Standard faction placement and private hand selection.
  - [ ] Add faction drafting once there are three playable militant factions eligible for the [two-player draft](../design/ADVANCED_SETUP.md#law-2472).
- [x] Add optional landmark setup and their two-seat effects.
- [x] Add durable match records, reconnectable player seats, and an explicit multiplayer undo policy.

## 5. Game setup and up to four players

- [ ] Add a pre-match setup flow in the local TUI and multiplayer lobby.
  - [x] Configure the map, seed, Standard or Advanced Setup, faction matchup, and optional landmarks for a two-seat TUI or hosted match.
  - [x] Choose the Base, Extensions, or Automation deck during setup, before shuffling and dealing. Reuse the deck options available through launch flags. See [Advanced Setup A.2](../design/ADVANCED_SETUP.md#law-105).
  - [x] Persist the two-seat configuration for replay and reconnects.
  - [ ] Add player count selection and validate setup choices for three and four seats.
  - [ ] Show setup choices and seat readiness to players in the multiplayer lobby.
- [ ] Expand gameplay to support two, three, and four human players.
  - [ ] Extend turn order, faction placement, deck composition, battle target selection, and response ordering to three and four seats.
  - [ ] Keep hands, legal commands, and game logs scoped to each seat in local and connected play. Preserve seeded replay and the multiplayer undo policy.
  - [ ] Verify seeded three- and four-player matches through victory in the local and connected TUIs, including reconnects. Keep the two-player checks passing.

## Deferred

- Defer bots and hirelings until their expanded rulesets are available.
- Defer browser play until after the native TUI and rules milestones.
