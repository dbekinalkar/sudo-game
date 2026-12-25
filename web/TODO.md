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

- [ ] Replace the preview-only bridge with a versioned WASM interface for match creation, restore, typed commands, legal choices, and seat-projected views and logs. Match native outcomes with fixed seeds and command fixtures.
- [ ] Store each room and match durably. Commit accepted commands and revisions before publishing updates. Restore pending decisions and RNG position after restart, and define handling for unsupported record versions.
- [ ] Derive the actor from the authorized session and seat. Validate command payloads and expected revisions. Deduplicate retries, reject stale submissions, and test concurrent requests and lost acknowledgments.
- [ ] Keep seeds, raw records, and private command details on the authority. Verify that views, events, API errors, and runtime logs expose only their intended information. Keep hosted game history read-only.

## 3. Ship the guest lobby and reconnect flow

- [ ] Add guest sessions and home, create, join, and resume routes. Support shareable invites, seat claims, and ready status. Define room expiry, host departure, and the behavior of multiple tabs on one seat.
- [ ] Give the host configuration for 2–4 seats, map, deck, setup mode, factions or eligible pool, and landmarks. Default to Campus and Base, show Reach guidance, and expose only combinations the core supports. Define how configuration changes affect readiness.
- [ ] Add revision notifications and reconnect recovery. Reload the authorized view and unresolved prompt before enabling actions. Show actionable messages for full rooms, invalid invites, missing sessions, and interrupted connections.
- [ ] Verify with four isolated browser sessions that readiness and seat claims survive refresh and server restart. Verify that guessing an invite or seat identifier cannot grant access to another seat's view.

## 4. Play a match to victory in the browser

- [ ] Implement interactive Standard placement and the Campus/Base match layout. Keep the board, phase, active seat, pending responder, scores, available actions, and seat log discoverable throughout the match.
- [ ] Implement the normal Init, Run, and Sync flow with move, build, recruit, compile, and phase completion for the first supported lineup. Show legal targets, costs, choices, and accepted outcomes from the authority. Preserve valid draft inputs after a rejection.
- [ ] Implement targeted battles and their nested prompts. Require an explicit pass when the defender has zero eligible Interrupts. Keep the public waiting view identical across eligibility cases and exclude bystanders from response controls.
- [ ] Show victory method, final standing, and the viewer's log. Verify seeded two- and four-seat Standard matches through victory, including reconnect during a battle and a completed turn with keyboard only at a narrow viewport.

## 5. Cover the supported rules and content

- [ ] Add Advanced Setup for supported seat counts, including draft locks, immediate faction placement, Worm profiles, and private keep-three. Verify reconnect during placement and private selection.
- [ ] Cover the current roster's faction boards and actions, all three decks, legal card payments, ordered and compound effects, and 3–4-seat Monopoly rules. Verify points, tiebreak, Monopoly, and coalition results.
- [ ] Render all six maps and their overlays, special routes, off-grid regions, and landmarks as the core verifies each player-count combination. Give the node list the same legal actions as the graph.
- [ ] Run seeded browser matches for two, three, and four seats. Compare projected state and logs with native fixtures and verify that recoveries preserve the correct responder, hand, and log. Gate any pending core content using the [core roadmap](../game/TODO.md).

## 6. Release hosted guest play

- [ ] Set up a staging deployment, smoke and browser checks in CI, and a deploy and rollback procedure that preserves saved rooms. Document configuration, retention, and recovery.
- [ ] Exercise session and room authorization, write and connection origin checks, rate limits, and invite expiry. Check that private state stays out of other seats' payloads, DOM, accessibility trees, and caches.
- [ ] Measure match creation, idle reconnect, command latency, replay time, and storage for long four-seat matches against hosting quotas. Test restart, reconnect, duplicate submissions, and a failed deployment in staging.
- [ ] Verify the complete guest flow on desktop and mobile with independent sessions, keyboard and touch, visible focus, announced prompts, and usable help. Release after the staging checks pass.

## 7. Link Discord accounts

- [ ] Add an optional Discord linking flow that preserves the current guest identity and active seats. Show success, cancellation, expired authorization, and accounts already linked elsewhere.
- [ ] Define unlinking and session recovery. Verify that linking, signing back in, and reconnecting after a restart restore the same seat without exposing another player's data.

## Deferred

- **Local browser practice.** If added, run the local authority in WASM and use a private handoff screen for shared devices. Verify undo, redo, and undo followed by the same action, including identical random results and the correct per-seat log.
- **Expanded content.** Keep bots and hirelings deferred until their expanded rulesets are ready. Follow the core roadmap for later factions and play above four seats.
