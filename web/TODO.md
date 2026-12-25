# SUDO web development TODO

**Release target.** Two to four humans can create or join a guest room, configure a match, play to victory on desktop or mobile, and reconnect to their own hand, choices, and log. Add Discord account linking after guest play is stable.

Work through the milestones in order. Check off each task after its relevant checks pass. The [web spec](../design/web/DESIGN.html) guides the interface, the [hosting plan](../design/web/HOSTING.md) guides deployment, and the [core roadmap](../game/TODO.md) tracks rules and content dependencies.

## 0. WASM baseline

- [x] Build the C++ core as WASM for the browser and Worker and serve a public Campus setup preview.
- [x] Add a smoke check for the WASM asset, setup endpoint, and SPA routing. See [local commands](README.md).

## 1. Complete the visual and interaction spec

- [x] Storyboard one four-seat Campus match from guest invite and setup through a normal turn, a battle, reconnect during a response, and victory. Show desktop and narrow layouts.
- [x] Mock home, join and resume, host configuration, readiness, Standard placement, and Advanced draft, placement, and private keep-three. Show host, acting seat, and waiting-seat views.
- [x] Mock the normal match, overlays and node inspector, faction boards, hand and log, action selection and payment, and phase completion. Include an example with a variant map and a special link or landmark.
- [x] Show the same battle from attacker, defender, and bystander seats. Include a pass-only Interrupt prompt, counter, dice, casualties, and follow-ups. Mock pending submissions, stale choices, reconnect, expired invites, and points and alternate victory results.
- [x] Record each screen's visible fields, permitted actions, empty and error states, and focus behavior. Check that a reader can follow setup and a complete turn without guessing what to do next.

## 2. Build the authoritative match service

- [x] Replace the preview-only bridge with a versioned WASM interface for match creation, restore, typed commands, legal choices, and seat-projected views and logs. Match native outcomes with fixed seeds and command fixtures.
- [x] Store each room and match durably. Commit accepted commands and revisions before publishing updates. Restore pending decisions and RNG position after restart, and define handling for unsupported record versions.
- [x] Derive the actor from the authorized session and seat. Validate command payloads and expected revisions. Deduplicate retries, reject stale submissions, and test concurrent requests and lost acknowledgments.
- [x] Keep seeds, raw records, and private command details on the authority. Verify that views, events, API errors, and runtime logs expose only their intended information. Keep hosted game history read-only.

## 3. Ship the guest lobby and reconnect flow

- [x] Add guest sessions and home, create, join, and resume routes. Support shareable invites, seat claims, and ready status. Define room expiry, host departure, and the behavior of multiple tabs on one seat.
- [x] Give the host configuration for 2–4 seats, map, deck, setup mode, factions or eligible pool, and landmarks. Default to Campus and Base, show Reach guidance, and expose only combinations the core supports. Define how configuration changes affect readiness.
- [x] Add revision notifications and reconnect recovery. Reload the authorized view and unresolved prompt before enabling actions. Show actionable messages for full rooms, invalid invites, missing sessions, and interrupted connections.
- [x] Verify with four isolated browser sessions that readiness and seat claims survive refresh and server restart. Verify that guessing an invite or seat identifier cannot grant access to another seat's view.

## 4. Play a match to victory in the browser

- [x] Implement interactive Standard placement and the Campus/Base match layout. Keep the board, phase, active seat, pending responder, scores, available actions, and seat log discoverable throughout the match.
- [x] Implement the normal Init, Run, and Sync flow with move, build, recruit, compile, and phase completion for the first supported lineup. Show legal targets, costs, choices, and accepted outcomes from the authority. Preserve valid draft inputs after a rejection.
- [x] Implement targeted battles and their nested prompts. Require an explicit pass when the defender has zero eligible Interrupts. Keep the public waiting view identical across eligibility cases and exclude bystanders from response controls.
- [x] Show victory method, final standing, and the viewer's log. Verify seeded two- and four-seat Standard matches through victory, including reconnect during a battle and a completed turn with keyboard only at a narrow viewport.

## 5. Cover the supported rules and content

- [x] Add Advanced Setup for supported seat counts, including draft locks, immediate faction placement, Worm profiles, and private keep-three. Verify reconnect during placement and private selection.
- [x] Cover the current roster's faction boards and actions, all three decks, legal card payments, ordered and compound effects, and 3–4-seat Monopoly rules. Verify points, tiebreak, Monopoly, and coalition results.
- [x] Render all six maps and their overlays, special routes, off-grid regions, and landmarks as the core verifies each player-count combination. Give the node list the same legal actions as the graph.
- [x] Run seeded browser matches for two, three, and four seats. Compare projected state and logs with native fixtures and verify that recoveries preserve the correct responder, hand, and log. Gate any pending core content using the [core roadmap](../game/TODO.md).

## 5.1. Improve web playability before release

Use the supplied `design/tui/Grove-TUI-Mockup.html` for interaction and information hierarchy. The tracked [TUI spec](../design/tui/TUI-DESIGN.html) documents the same layout patterns. Update the [web storyboard](../design/web/STORYBOARD.html) to show how those patterns work in the browser.

### Prototype an IBM turn

- [x] Mock a normal IBM Run turn that enters the job queue, moves into battle, pauses for a response, and returns to the queue. Show the desktop layout, the acting and waiting seats, and opponent inspection during an unfinished action. Keep the active prompt and affected clearing visible together.

### Redesign the map

- [ ] Enlarge clearings and replace slash-delimited counts with faction-marked piece badges. Show the clearing ID and suit, occupied faction pieces and counts, control, services and slot capacity, and any landmark. Use icons, short labels, and grouped markers. Put full inventories and rule explanations in the inspector. Test a crowded four-seat clearing.
- [ ] Explore curved links, clearer spacing, and a distinct board background. Keep normal routes, closed links, backbones, bridges, barriers, and region boundaries distinguishable. Test crossings and overlays on dense variant maps. Preserve the engine topology and provide the same selections through the keyboard-accessible node list.
- [ ] Apply the deck palette across nodes, cards, and payments: Compute red, Storage orange, Network yellow, and Root blue. Pair suit colors with names or symbols. Use separate faction markers and distinct states for selection, legal targets, and the current response site.

### Explain rules and separate public information

- [ ] Show what each card, piece, service, landmark, faction ability, and action does at the point of use. Include timing, cost, target, and result where relevant. Use the [deck reference](../design/game/DECKS.md) and [game rules](../design/game/README.md) for rules text. Add short flavor text where it fits and label it distinctly from rules.
- [ ] Add persistent Board, Faction, Hand, Players, Log, and Help tabs. Give the Players tab a selectable public board for each rival, with score, hand count, deployed units by clearing, structures, public effects, and faction tracks. Preserve the active action draft when opening an inspector or switching tabs. Keep private information scoped to the authorized viewer.
- [ ] Show the latest relevant events during play and keep the full seat-specific transcript in Log. Group related events, and remove stray placeholder text such as the literal `null` shown above the board.

### Show turn and response progress

- [ ] Add an authority-derived round and turn counter, active faction, and Init → Run → Sync indicator that stay visible across tabs. Keep the displayed turn stable during nested effects and responses. Restore it consistently on reload and reconnect.
- [ ] Show faction-specific progress within a phase. For IBM, mark completed jobs, the current job and its column, and what comes next. Keep the originating job visible through a nested battle and identify the responding seat separately. Give observers the same waiting state regardless of the responder's eligible cards.

### Drive inputs from legal engine choices

- [ ] Expose a typed, seat-scoped, revisioned query for available actions and legal next choices given a partial selection. Return only authorized options. Cover sites, routes, quantities, defenders, payments, job choices, casualties, and ordered effects. Keep option generation aligned with the engine's command rules.
- [ ] Build the ordinary action flow from those options. Filter dependent fields, constrain count controls, highlight legal board targets, and show costs before confirmation. Remove raw command entry from the normal play path. Retain server-side validation for stale or unauthorized submissions and requery on revision changes, preserving selections that are still legal.

### Verify the redesign

- [ ] Walk through the IBM turn and battle on desktop with keyboard and pointer. A player unfamiliar with IBM can explain the chosen card, inspect an opponent, identify the current phase and job, and reach confirmation without entering an invalid combination or consulting the rulebook. Verify reconnect during the response and inspect bystander views for private information.

## 6. Release hosted guest play

- [ ] Set up a staging deployment, smoke and browser checks in CI, and a deploy and rollback procedure that preserves saved rooms. Document configuration, retention, and recovery.
- [ ] Exercise session and room authorization, write and connection origin checks, rate limits, and invite expiry. Check that private state stays out of other seats' payloads, DOM, accessibility trees, and caches.
- [ ] Measure match creation, idle reconnect, command latency, replay time, and storage for long four-seat matches against hosting quotas. Test restart, reconnect, duplicate submissions, and a failed deployment in staging.
- [ ] Verify the complete guest flow on desktop and mobile with independent sessions, keyboard and touch, visible focus, announced prompts, and usable help. Release after the staging checks pass.

## 7. Link Discord accounts

- [ ] Add an optional Discord linking flow that preserves the current guest identity and active seats. Show success, cancellation, expired authorization, and accounts already linked elsewhere.
- [ ] Define unlinking and session recovery. Verify that linking, signing back in, and reconnecting after a restart restore the same seat without exposing another player's data.

## Deferred
- **Phone layout.** Adapt the desktop playability redesign for narrow screens and touch after milestone 5.1.

- **Local browser practice.** If added, run the local authority in WASM and use a private handoff screen for shared devices. Verify undo, redo, and undo followed by the same action, including identical random results and the correct per-seat log.
- **Expanded content.** Keep bots and hirelings deferred until their expanded rulesets are ready. Follow the core roadmap for later factions and play above four seats.
