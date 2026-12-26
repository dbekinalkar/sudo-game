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

- [x] Enlarge clearings and replace slash-delimited counts with faction-marked piece badges. Show the clearing ID and suit, occupied faction pieces and counts, control, services and slot capacity, and any landmark. Use icons, short labels, and grouped markers. Put full inventories and rule explanations in the inspector. Test a crowded four-seat clearing.
- [x] Explore curved links, clearer spacing, and a distinct board background. Keep normal routes, closed links, backbones, bridges, barriers, and region boundaries distinguishable. Test crossings and overlays on dense variant maps. Preserve the engine topology and provide the same selections through the keyboard-accessible node list.
- [x] Apply the deck palette across nodes, cards, and payments: Compute red, Storage orange, Network yellow, and Root blue. Pair suit colors with names or symbols. Use separate faction markers and distinct states for selection, legal targets, and the current response site.

### Explain rules and separate public information

- [x] Show what each card, piece, service, landmark, faction ability, and action does at the point of use. Include timing, cost, target, and result where relevant. Use the [deck reference](../design/game/DECKS.md) and [game rules](../design/game/README.md) for rules text. Add short flavor text where it fits and label it distinctly from rules.
- [x] Add persistent Board, Faction, Hand, Players, Log, and Help tabs. Give the Players tab a selectable public board for each rival, with score, hand count, deployed units by clearing, structures, public effects, and faction tracks. Preserve the active action draft when opening an inspector or switching tabs. Keep private information scoped to the authorized viewer.
- [x] Show the latest relevant events during play and keep the full seat-specific transcript in Log. Group related events, and remove stray placeholder text such as the literal `null` shown above the board.

### Show turn and response progress

- [x] Add an authority-derived round and turn counter, active faction, and Init → Run → Sync indicator that stay visible across tabs. Keep the displayed turn stable during nested effects and responses. Restore it consistently on reload and reconnect.
- [x] Show faction-specific progress within a phase. For IBM, mark completed jobs, the current job and its column, and what comes next. Keep the originating job visible through a nested battle and identify the responding seat separately. Give observers the same waiting state regardless of the responder's eligible cards.

### Drive inputs from legal engine choices

- [x] Expose a typed, seat-scoped, revisioned query for available actions and legal next choices given a partial selection. Return only authorized options. Cover sites, routes, quantities, defenders, payments, job choices, casualties, and ordered effects. Keep option generation aligned with the engine's command rules.
- [x] Build the ordinary action flow from those options. Filter dependent fields, constrain count controls, highlight legal board targets, and show costs before confirmation. Remove raw command entry from the normal play path. Retain server-side validation for stale or unauthorized submissions and requery on revision changes, preserving selections that are still legal.

### Verify the redesign

- [x] Walk through the IBM turn and battle on desktop with keyboard and pointer. A player unfamiliar with IBM can explain the chosen card, inspect an opponent, identify the current phase and job, and reach confirmation without entering an invalid combination or consulting the rulebook. Verify reconnect during the response and inspect bystander views for private information.

## 5.2. Make the whole turn understandable

Use the [interface guidelines](../design/web/INTERFACE-GUIDELINES.md). Keep these milestones desktop-first. Start with IBM, then verify the approach against the other supported factions.

- [x] Prototype a faction reference sheet that stays available during play. Show the complete ordered Init, Run, and Sync sequence, including mandatory steps, optional actions, and conditional branches. Mark completed, current, upcoming, skipped, and waiting steps. Keep future branches visible as rules or conditions without claiming which branch will occur.
- [x] Give the authority's turn state enough detail to highlight the exact faction step, including the current IBM job and a nested response. Keep the same step and highlights after reconnect. Verify that the sheet explains what comes next even when the player has no legal choice at the current step.
- [x] Add optional explanations at the point of use. Put a labeled info button beside unfamiliar actions, operator choices, and turn steps. Open help on click or keyboard activation, keep the board and draft available, and restore focus when it closes. Show one-line effects and costs on the controls where they affect the current choice.
- [x] Show all four IBM System Operators side by side at initial selection and replacement. Explain each operator's two System Job columns, trigger, and effect. Contrast Strike's extra hit while attacking with Salvage's extra point when removing an enemy service or token. Use the [System Operator reference](../design/game/LAW.md#law-400) and indicate current and unavailable operators.
- [x] Give IBM's optional Compile step its own heading within Run. Show legal compile choices when available. Otherwise explain the block from the current authorized state and offer **Pass compile**. After the pass, highlight **Run Jobs** or the next step returned by the engine. Keep the action distinct from ending Run and entering Sync. Verify both paths and a return from a nested battle. [IBM Run rules](../design/game/LAW.md#law-184)

## 5.3. Make clearings the center of the board

- [x] Redesign desktop map layouts around substantially larger clearings. Test a busy clearing with four factions and several services. Check landmark placement in the map variants. Keep suit, occupants, and ownership legible at the default view. Move secondary detail into the inspector, and preserve access to every clearing on denser maps.
- [x] Route links to deliberate ports on their actual clearings. Use bends, lanes, spacing, and crossing treatments to prevent lines from touching unrelated nodes or masquerading as shared segments. On Campus, verify that the **A3–C2 backbone** reads as one connection and that **B4** reads only as the endpoint of its two ordinary routes. Check dense maps at supported desktop widths against the [map topology](../design/game/MAPS.md#campus).
- [x] Make the selected clearing unmistakable with a persistent outline and label. Match it to the inspector's ID, suit, and selection accent. Give keyboard focus, legal targets, and the current response site distinct treatments. Verify selecting and switching clearings on the graph and in the node list.
- [x] Use distinct colored suit and faction symbols on the board and in the legend. Carry the same suit symbols into card tiles and the clearing inspector. Pair piece and service marks with names in the inspector.

## 5.4. Make action results visible

- [x] Add a seat-specific result summary to the match view. Group the changes from an accepted action into one readable result. Show source and destination for moves, placement or payment for builds and compiles, and dice, losses, and points for battles when visible to the seat. Link each result to the affected clearing and its log entry.
- [x] Verify the desktop sequence in live play. Compare operators, follow the full turn, check the blocked Compile explanation, pass into the queue, distinguish the Campus backbone from B4's routes, and recover the outcomes of a move and battle. Check acting and observing seats, keyboard use, and reconnect. Keep private outcomes out of public prompts and summaries.

## 5.5. Animate action results

- [x] Prototype brief motion for moves, placement and removal of pieces, dice results, score changes, and turn handoffs. Show the source, destination, or affected clearing. Animate the accepted outcome and keep the settled result readable after the motion ends.
- [x] Drive animations from fresh seat-visible events. Group effects from one action, preserve keyboard focus and the active prompt, and keep input responsive. Skip old events on load or reconnect. Avoid replaying an animation when an update is delivered twice.
- [x] Honor the system reduced-motion preference and offer an in-game override. Show equivalent static highlights and result text. Verify a move, a multi-step battle, and successive actions with motion enabled and reduced, including bystander views and reconnect.

## 5.6. Add and mix game sounds

- [x] Create short, distinct cues for a response due, a move or placement, a battle result, and match completion. Map them to fresh seat-visible events. Keep a visual equivalent for each cue, and ensure a public waiting state sounds the same regardless of the responder's private options.
- [x] Start with a conservative effects volume. Offer persistent mute and volume controls, with sound enabled only after a player gesture. Combine cues from a single action where possible, and suppress repeats on refresh, reconnect, or duplicate delivery.
- [x] Match active cue levels within ±1 dB of the −24 dBFS reference and record the measurements in the [run ledger](PLAYTEST.md#playback-checks).
- [x] Measure the maximum one-voice mix and verify at least 3 dB of digital peak headroom. Test gesture gating, mute, persistent volume, and silent reconnect.
- [ ] Audition all four cues at the default slider setting on physical headphones and speakers. Confirm comfortable loudness and comparable perceived levels at a fixed output setting. Adjust and remeasure any cue that stands out.

## 5.7. Playtest every supported faction

- [x] Keep a [run ledger](PLAYTEST.md) with a repeatable fixture, faction, setup, deck, map, seat count, phase and step, expected result, observed result, and evidence. Distinguish branches exercised in the browser from branches covered by rule fixtures or awaiting a runnable setup.
- [x] Run desktop samples from setup through Init, Run, and Sync as Microsoft, IBM, GNU, Worm, and Virus. Exercise mandatory, optional, conditional, and blocked steps, faction-specific actions, and nested prompts. Include IBM compile and pass, operator replacement, Worm profiles, and private decisions. Use alternate seeds or checkpoints to reach branches that a single game cannot cover.
- [x] Review the board, turn sheet, context help, legal inputs, results, motion, and playback controls against the [interface guidelines](../design/web/INTERFACE-GUIDELINES.md) during each run. Include actor and observer views, keyboard use, reconnect, reduced motion, and muted play. Keep unsupported content separate in the ledger.
- [x] Log breakage with reproduction steps and expected behavior. Fix each reproducible issue and rerun the failing step before expanding the matrix. Finish with a clean desktop demo run and retain the evidence and regression checks.
- [ ] Have a player unfamiliar with IBM review a complete desktop turn, a nested response, and a reconnect. Ask them to explain what comes next and what changed after their action.

## 5.8. Select targets on the board

- [x] Move clearing, region, and map target selection out of the action panel and onto the board. Present choices within a clearing at that clearing. Keep the panel for instructions, non-map choices, and confirmation.
- [x] Highlight legal clearings at each step with a moving yellow border. Keep a steady yellow outline with reduced motion and support keyboard selection.
- [x] In Microsoft’s March, animate the first move and show the resulting piece counts before offering legal targets for the optional second move. Keep the draft reversible until confirmation and submit both moves as one March.
- [x] Verify one- and two-move Marches, Back and Cancel, and an interrupted March in the desktop browser. Check pointer, keyboard, reduced motion, and that clearing choices appear only on the board.

## 5.9. Explain key terms and name factions in the log

- [x] Add click and keyboard info popups beside key terms in action drafts. Start with Microsoft HQ and the three starting services.
- [x] Explain each Microsoft Build choice, including what the service does, its current license cost and VP award, and which licenses can pay for it.
- [x] Show faction names in turn headers, log entries, and linked results after setup. Keep seat labels during setup and keep each player’s log filtered.

## 5.10. Polish the desktop match screen

**Direction** — A technical, tactile strategy board drawn like a printed network diagram. Make clearings and piece movement the focus. A legal route lights up between its two clearing ports.

- [x] **Spacing.** Use a 4 px rhythm. Give Back, Cancel, and Confirm a reserved footer so Build choices and help stay clear of it.
- [x] **Color and icons.** Use flat graphite surfaces and quiet dividers. Keep faction and suit colors where they carry meaning. Use consistent symbols for pieces and services, with readable names in help and the inspector.
- [x] **Copy and type.** Show each service’s role, license cost, and VP together. Use License Generator, Build Server, and Deployment Server consistently. Put the active job and responder beside the action. Make clearing IDs larger and align counts with tabular numerals.
- [x] **Layout and details.** Give the board the most visual weight. Align faction counts and services inside clearings, fit the IBM queue into compact rows, and keep info popups fully visible with focus returned on close.
- [x] **Visuals and motion.** Distinguish selection, legal targets, battle responses, keyboard focus, and results. Use a brief yellow sweep for new targets and animate resolved movement along its route. Provide steady equivalents for reduced motion.
- [x] **Review.** Compare the Microsoft Build and IBM Counter screens at 1280×800 and 1440×920. Verify an uninterrupted and interrupted March, a crowded clearing, keyboard play, and reduced motion.

Polish checklist informed by [unslop by Damir Sokolovsky](https://heydamir.design/unslop).

## 5.11. Share the asset and label vocabulary

- [x] Create a web asset library with a named dictionary for faction and suit colors, icons, and sound cues. Use CSS custom properties for colors, shared icon definitions with accessible names, and a cue catalog for sound IDs and levels. Use those sources across the board, cards, queue, action controls, and feedback settings.
- [x] Replace IBM’s current glyph with a recognizable mainframe mark. Check it at clearing, score, and player-tab sizes. Preserve the existing faction colors and give each icon a readable text equivalent.
- [x] Give selections two distinct separators, such as **Selected → A3 · Network**. Use canonical action labels for headings, confirmation buttons, and accessible names. Verify **Run IBM job** and **Confirm Run IBM job**, along with Microsoft and GNU capitalization.

## 5.12. Keep the action rail visible and the board in frame

- [x] Make the action rail part of the shared match shell across Board, Hand, Turn sheet, Players, Log, and Help. Put acting faction, Init/Run/Sync, current step, and response context next to the controls. Show actions used and the action limit inside Microsoft’s Run context.
- [x] Condense the in-match title and seat chrome. Put faction names and VP on one compact scoreboard and mark the local player once. Keep round and turn easy to find. Fold the map name, node-list toggle, and route and suit key into compact board controls with accessible labels.
- [x] Assign scrolling to explicit regions such as the hand, log, and long action lists. Keep the action rail and its confirmation row visible, and keep the board from moving when tabs, drafts, or help change. Preserve keyboard access to content inside each scroll region.
- [x] Fit the map using the actual clearing sizes. Keep every clearing, its controls, and its outer focus and target rings inside the canvas, including edge clearings and crowded states. Check all supported maps at 1280×800, 1366×768, and 1440×920, including browser zoom and node-list fallback.
- [x] Give legal targets a looping golden sweep until the choice is made, canceled, or superseded. Draw it outside the suit-colored clearing border. Keep a steady outer ring in reduced-motion mode and distinguish it from selection, keyboard focus, and battle responses.

## 5.13. Put hand and card costs within reach

- [x] Add a compact, partially exposed hand to Board. Lift or fan a card on hover and keyboard focus without shifting the board. Activate it to open Hand at that card. Check long hands, an empty hand, and reduced motion.
- [x] Show card timing and a separate **Compile cost** field. Use the shared suit symbols plus text equivalents for counts and mixed or wildcard costs. Show free compilation and cards without a compile cost distinctly. Apply the same format in Hand and contextual card previews.
- [x] Keep the hand preview and any card details seat-private. Check the acting player and observers during setup, an interrupt, and reconnect.

## 5.14. Show off-board public information

- [x] Project public module ownership and remaining market stock from the rules engine. Show module name, owner and count, and copies still available to compile. Distinguish Worm inventory from the shared market where applicable. Verify compilation, transfers, depletion, and reconnect without exposing private cards.
- [x] Focus Players on public information that the map does not already show. Remove the deployed-pieces section and retain useful public counts, tracks, and faction-specific panels.
- [x] Give Microsoft three rows of square service-track cells for Build Servers, License Generators, and Deployment Servers. Mark placed and available positions and label the gain for uncovering each slot, including VP and extra draws. Derive values and occupancy from the rules engine and verify placement and loss.
- [x] Keep IBM’s job queue compact. Use aligned job numbers, colored suit symbols with accessible names, and distinct queued and resolving states. Show completed jobs with a quiet, accessible mark in place of repeated “Done” text. Remove the raw Faction state panel from the normal Turn sheet and keep it in the debug view.

## 5.15. Keep unavailable actions visible and controls readable

- [x] Show stable action lists for each supported faction and phase. Keep an expected action such as Microsoft Battle visible and disabled when it has no legal choices. Give a short seat-appropriate explanation when available. Keep server validation authoritative and preserve the ambiguity of interrupt windows.
- [x] Use a consistent anchored popup for every Info control, including Turn sheet steps. Opening or closing help must preserve layout and draft state. Support click, keyboard, Escape, and focus return. Verify the popup is fully visible inside the viewport.
- [x] Make Microsoft’s Build service choices visibly interactive, with a gold selection treatment distinct from suit colors and keyboard focus. Give primary confirmations a neutral, high-contrast label so faction text coloring cannot override it. Check enabled, disabled, hover, and focus states for **Confirm build** and **Confirm Run IBM job**.

## 5.16. Verify the follow-up playability changes

- [x] Replay Microsoft setup, Build, Compile, and unavailable Battle. Verify each other supported faction has stable actions and exercise IBM’s queue, a multi-step response, and SYSTEM ABEND.
- [x] Test a crowded map and a long hand across the desktop sizes above. Check keyboard and pointer selection, reduced motion, all tab transitions, popup and confirmation contrast, two-leg March, and reconnect. Record defects and rerun the affected fixtures before checking off the milestone.

## 5.17. Run the four-player unslop loop

- [x] Launch the web app and use the unslop skill to audit a fresh desktop game with four independent player sessions. Start at the lobby and play through a win or the end of turn 20, whichever comes first. Count individual turns, using the match’s turn counter.
- [x] Pause after every button press and every visible game-screen update. Review the affected player views, including observers when their screens change. Record any issue in a separate `web/UNSLOP-TODO.md` with the run, setup, turn, seat, action, expected behavior, and observed behavior. Save evidence without session credentials or private player data. Commit the audit before fixing issues.
- [x] Fix the recorded issues and rerun their reproductions. Commit the fixes and update the audit with the results. Start a fresh four-player run from the lobby after each fix pass.
- [x] End the loop only when a complete run to a win or the end of turn 20 finds no issues. Record the final run’s setup, stopping point, and result in `web/UNSLOP-TODO.md` and commit it.

## 5.18. Move clearing information onto the board

- [x] Show every public clearing token with a named icon and count on the map, including Microsoft licenses and GNU Adoption. Verify additions, removals, crowded nodes, and the node list.
- [x] Remove the Clearing and Latest result dock. Open clearing details from a separate map Info button without choosing a game target. Clicking empty map space deselects the clearing without changing the action draft. Keep results in Log and preserve map feedback.
- [x] Position every Info popup before its first visible frame. Check Microsoft Build at the right edge, clearing details, keyboard dismissal, and focus return.

## 5.19. Make turn and action controls easier to scan

- [x] Apply consistent color and bold type to Init, Run, and Sync in match text. Give the active phase a colored background and neutral foreground. Keep separators independent of active state.
- [x] Restore Microsoft and IBM colors on their confirmation labels. Use a dark surface and faction-colored border with readable hover, focus, and disabled states.
- [x] Capitalize IBM job columns. Put column choices above a compact card preview and keep them reachable without scrolling past card details. Advance from Pass compile to Run Jobs in one activation.
- [x] Use assigned faction names in waiting messages and use seat numbers during unassigned setup.

## 5.20. Make public information compact

- [x] Add a separate Modules tab with a shared icon and readable name for each module. Keep public ownership, stock, and Worm inventory in that tab.
- [x] Condense public player counts and effects. Put Microsoft service tracks side by side where they fit, retaining square cells and accessible rewards.

## 5.21. Repeat the four-player unslop loop

- [x] Verify the new controls at supported desktop sizes, including keyboard play, reconnect, and observer views.
- [x] Start a fresh game in four independent guest browsers and use the unslop skill at each button press and visible game update. Play through a win or the end of turn 20.
- [x] Commit findings in `web/UNSLOP-TODO.md` before fixing them. Verify and commit each fix, then repeat from a fresh lobby. Close the milestone after a full run flags no remaining issues.

## 5.22. Bring lobby and placement up to date

- [ ] Expose the expanded human-playable roster, Worm packs, and two Worm slots where eligible. Share engine eligibility and Reach guidance with the lobby. Explain excluded combinations before readiness, including Worm and Dancing Bears eligibility and the two-seat draft requirement for three eligible militants.
- [ ] Label the three setup paths clearly. Standard uses fixed factions and Standard placement. Advanced with a fixed roster adds the Advanced starting hand and optional landmarks while retaining Standard placement. Advanced draft applies each dealt faction card's placement rules. Show and confirm the core's Standard fallback when a two-seat pool is too small.
- [ ] Show draft pick order, locks, dealt profiles, placement progress, and private keep-three. Restore the acting seat and its unfinished step after reconnect.
- [ ] Use engine-provided legal choices for each placement step, including partial selections, open slots, off-grid regions, and homeland distance fallback. Highlight legal map targets and offer the same choices in the keyboard-accessible node list.
- [ ] Resolve the known Microsoft Advanced placement mismatch in the core before enabling the affected choices. Apply the prescribed adjacency preference to HQ placement and verify that a legal connected group can be chosen without maximizing the number of non-adjacent homelands across the map. [Advanced placement rules](../design/game/ADVANCED_SETUP.md#advanced-setup-cards)

## 5.23. Verify variant maps and landmarks at every seat count

- [ ] Exercise all six maps with two to four seats in the browser. Expose Outage's legal overlay combinations and Relay or Shuttle relocation where supported. Compare rendered suits, links, off-grid regions, hosts, and landmark sites against the engine.
- [ ] Guide opening Firewall links, Shuttle travel, Hub effects, and landmark responses with legal targets and clear feedback. Keep ordinary links, backbones, the Partition Bridge, and the Barrier visually distinct at desktop sizes.

## 5.24. Add the expansion faction panels and actions

Use the existing turn sheet, public information tabs, map targeting, Info popups, and asset library for each faction. Cover setup, a full turn, scoring, and response prompts. [Core faction roadmap](../game/TODO.md#7-later-faction-content)

- [ ] **AWS and AT&T.** Show the Private Cloud, managed services, quotas, and outages. Show AT&T's public hand, Credits, Exchanges, Payments, and Balance, with guided Data, Transit, and Lease purchases.
- [ ] **Botnet and AI Swarm.** Separate public payload locations from owner-only types and Probe results. Show Objectives, Model Rack, Overload, Cascade, and Loot choices.
- [ ] **Scale AI and SpaceX.** Show Workflow columns, public sample types and authorized values, and Bounty prompts. Show station modes, Orbital matching, and Constellation draw and discard routing.
- [ ] **CrowdStrike and Dancing Bears.** Show Endpoints, Reserves, Exception, Audit, and shared-defense choices. Show Cell rotation, Arsenal, Persistence, and Asset capture and release.
- [ ] Extend the WASM and Worker contracts for each faction's typed actions, legal prefixes, viewer-specific state, and pending responses. Update the storyboard and add named icons, rules help, and result feedback for the new pieces and actions.

## 5.25. Support expansion Worm profiles and two-Worm matches

- [ ] Show each pack's available profiles and explain starting modules and special abilities before selection. Guide all nine expansion abilities, including out-of-turn battle choices, damage selection, and Coerce payments.
- [ ] Distinguish the two Worms by seat and profile on the board, Modules tab, turn controls, and log. Show independent pawns, inventories, and relationships alongside the shared Subroutine market.
- [ ] Guide abandoned-host selection for two Worms and AI Swarm. Keep face-down module options private to the responder and reveal acquisitions as the rules allow. Verify reconnect during the choice and when both Worms have pending damage.

## 5.26. Verify expansion matches in the browser

- [ ] Run seeded Standard and Advanced draft fixtures at two, three, and four seats. Compare seat views, logs, legal choices, and outcomes against native fixtures. Verify existing records and new expansion records across Worker restart and reconnect.
- [ ] Replay SpaceX and CrowdStrike sharing a defense, Virus Log and Constellation routing, and AT&T Transit and Lease across variant maps. Verify that private prompts and values stay out of observers' payloads and rendered views.
- [ ] Play a desktop sample for every added faction and exercise each Worm profile. Record and fix regressions in action explanations, map targeting, layout stability, and result feedback. Repeat the four-player unslop loop through victory or turn 20 using an expansion roster. [Audit ledger](UNSLOP-TODO.md)

## 5.27. Unify action selection feedback

- [x] Replace spinning borders with a synchronized ring that ripples outward from every selectable action button, confirmation, and map target. Show a steady ring with reduced motion.
- [x] Use a double border for selected items and a thick dashed border for choices that become unavailable. Keep the original appearance and animation phase for controls whose status stays the same. Keep suit borders and keyboard focus distinct.
- [x] Check action-to-target transitions, backtracking, submission, observer views, and reconnect. Verify that the rings do not shift controls, clip at desktop sizes, or imply that a disabled control can be activated.

## 5.28. Run the action feedback unslop loop

- [x] Start a fresh four-seat desktop match in independent browser sessions. Review every button activation and visible update through victory or turn 20, including unaffected controls and seats that are waiting.
- [x] Record and commit findings in [UNSLOP-TODO.md](UNSLOP-TODO.md), fix and verify them, and repeat from a fresh room until a complete run finds no issues.

## 6. Release hosted guest play

- [ ] Set up a staging deployment, smoke and browser checks in CI, and a deploy and rollback procedure that preserves saved rooms. Document configuration, retention, and recovery.
- [ ] Exercise session and room authorization, write and connection origin checks, rate limits, and invite expiry. Check that private state stays out of other seats' payloads, DOM, accessibility trees, and caches.
- [ ] Measure match creation, idle reconnect, command latency, replay time, and storage for long four-seat matches against hosting quotas. Test restart, reconnect, duplicate submissions, and a failed deployment in staging.
- [ ] Verify the complete guest flow on desktop and mobile with independent sessions, keyboard and touch, visible focus, announced prompts, and usable help. Release after the staging checks pass.

## 7. Link Discord accounts

- [ ] Add an optional Discord linking flow that preserves the current guest identity and active seats. Show success, cancellation, expired authorization, and accounts already linked elsewhere.
- [ ] Define unlinking and session recovery. Verify that linking, signing back in, and reconnecting after a restart restore the same seat without exposing another player's data.

## Deferred

- **Phone layout.** Adapt the desktop playability redesign for narrow screens and touch after the desktop milestones.
- **Local browser practice.** If added, run the local authority in WASM and use a private handoff screen for shared devices. Verify undo, redo, and undo followed by the same action, including identical random results and the correct per-seat log.
- **Expanded content.** Keep bots and hirelings deferred until their expanded rulesets are ready. Follow the core roadmap for play above four seats.
