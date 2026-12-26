# Four-player desktop audit

This audit uses the unslop skill by Damir Sokolovsky ([@heydamir](https://x.com/heydamir), CC BY 4.0). The board is a printed network diagram with compact controls. Suit and faction colors carry game information, and moving pieces are the main visual feedback.

## Pass 1

- **Setup** Campus, Base deck, Standard placement. Four independent Chromium guest sessions for Microsoft, IBM, GNU, and Virus at 1280×800, 1366×768, and 1440×920.
- **Live run** Reached turn 5 with 126 button presses and 2,639 observations across four seats. The runner stalled while waiting for controls. A fresh run records the last command, revision, and choice index so the failure can be reproduced.
- **Visual replay** Checked the seeded Microsoft Build step at 1280×800 in Chromium. This reproduced two clarity issues separate from the live-run timeout.

## Issues

- [x] **Build help covers adjacent choices.** Microsoft, seat 1, round 2 turn 3, Campus/Base seeded replay 42. Open the Build Server information popup. Expected the popup beside the rail so the service choices remain visible. It opens over Build Server and Deployment Server.
- [x] **Board hand clips the card name at rest.** Same replay and seat. Expected the exposed portion of each card to include its whole name line. The strip cuts into the name line while the suit is fully readable.

## Retests

- The next live Campus/Base run reached the end of turn 20 with 454 button presses and 10,994 screen observations. No automated checks flagged issues. It did not reproduce the first runner stall.
- The Build replay at 1280×800 now places the popup outside the rail, keeps all three service choices visible, and returns focus on Escape. The card-name line is fully visible within the hand strip at rest. The browser fixtures assert both positions.

## Service-track follow-up

- [x] **A rebuilt service slot reads “Setup.”** Campus, Base, Standard, seed 5. Virus replaces Microsoft’s Build Server in A2 on turn 6. The first Build Server slot becomes available again with a 0 VP placement reward. Label it with its actual reward so it reads as a slot that can be rebuilt during normal play.
- **Retest** The seed 5 browser replay shows the first Build Server slot as available with +0 VP in Virus’s public view after the replacement. Both WASM seats agree about the slot. A separate seed 28 replay checks Compiler stock, depletion, transfer to Worm inventory, and the public module table after reload.

## Checkpoint runner follow-up

- [x] **A background seat can stall the checkpoint runner.** Campus, Base, Standard, turn 14, IBM seat 2, revision 123. Expected the runner to continue when **Run IBM job** offered a blocked Recruit job and its explicit SYSTEM ABEND choice. The runner timed out waiting for the option. Replaying the same saved game position in Chromium rendered the enabled option and the Worker returned the legal choice. The wait used animation frames, which Chromium can suspend for background pages. Poll the DOM on a timer so the wait can advance for an inactive seat.
- [x] **The timer-only audit still stalled in another room.** Campus, Base, Standard, turn 1, IBM seat 2, revision 7, third choice checkpoint. The runner waited for revision 8, while Worker logs showed the room never received an action submission. The earlier animation-frame explanation was inconclusive. Keep waiting for the draft options or a new revision, and exercise the existing keyboard activation for action buttons as well as pointer activation for navigation.

- **Retest** Replayed the exact IBM positions at revisions 123, 7, and 9 with the audit’s keyboard activation and timer polling. All three advanced to the next revision. The runner now activates the guest’s page before sending input and records which draft controls remained if a wait fails.

## Reconnect layout

- [x] **Connection status pushes the bottom of the rail off-screen.** Campus, Base, Standard, setup revision 0 at 1280×800, Microsoft seat 1 observing IBM placement. A temporary connection interruption appeared above the match shell, and the rail extended below the desktop viewport. Expected the status to remain legible while the match shell stays the same size.
- **Retest** Interrupted and restored the Microsoft guest’s browser network connection at 1280×800. The status was visible during both transitions, and the rail bounds remained identical. The four-seat browser smoke test now repeats that check.

## Confirmation labels

- [x] **The GNU response caption has mixed case.** A GNU response-order confirmation passes “GNU order” through a helper that lowercases the first character, producing “Confirm gNU order.” Preserve a faction acronym at the start of a confirmation. Keep the established **Confirm build** and **Confirm Run IBM job** captions.
- **Retest** The seeded GNU response-order replay checks **Confirm GNU order** during the nested response and submits it successfully.

## Crowded clearing on an incoming update

- [x] **An edge clearing can clip before the map finishes laying out.** Campus, Base, Standard, Virus Replicate in turn 12 at revision 94. Microsoft’s observer at 1280×800 saw a clearing or its ring extend beyond the canvas during the incoming render. The fallback position is applied before the actual clearing height is measured. Fit the clearing and draw connections as soon as the new board is mounted, before it reaches the screen.
- **Retest** The desktop map suite observes the DOM as each graph appears and checks the space around every clearing. A crowded B4 fixture includes four factions, three services, a landmark, and HQ. The first render and the settled board passed at all three desktop sizes.

## Recovery checkpoints

- [x] **A successful reconnect is reported as an audit failure.** The Campus/Base run after the clearing fix finished turn 20 with 479 button presses and 9,560 observations. The layout checks passed. The IBM observer displayed a reconnect message around turn 3 and reached the accepted GNU Commit revision before play continued. The audit currently treats the message itself as a failure. Record these events and verify that the affected seat recovers its controls and the current revision within the recovery window.


## Final run

- **Setup** Campus, Base deck, Standard placement, with Microsoft, IBM, GNU, and Virus in four independent Chromium guest sessions. The run used the local Worker at 1280×800, 1366×768, and 1440×920.
- **Result** Reached the end of turn 20 with 528 button activations and 10,394 screen observations. The run used ordinary browser controls from room creation through the last turn. The checkpoint audit reported zero issues and zero reconnects.
- **Verification** All 108 native tests passed. The browser and WASM suites passed seeded victories, private hands and responses, module transfers, service loss, SYSTEM ABEND, two-leg March, keyboard controls, reduced motion, and reconnect. The induced disconnect test confirmed that the status overlay preserves the rail’s bounds.

## Board and turn-control follow-up

- [x] **Phase words in static Info content miss their accent.** At 1280×800 in the seeded Campus/Base Microsoft Build replay, open Build Server Info. The rail highlights **Run**, but the same word in the popover opens in body text. Render static descriptions before the shared faction and phase text pass so the first frame uses the same vocabulary.
- **Retest** The first-frame Build popup check passed at 1280×800. The browser fixture and rendered screenshot both showed the Run accent inside Build Server help.


### Four-player rerun

- **Setup** Campus, Base deck, Standard placement. Microsoft, IBM, GNU, and Virus played in four independent local Worker guest sessions at 1280×800, 1366×768, and 1440×920.
- **First pass** Reached the end of turn 20 with 481 button activations and 9,302 screen observations. The automated checks were clean. The visual Build replay found the missing phase accent recorded above.
- **Final pass** Started a fresh room after the popup fix. Reached the end of turn 20 with 472 button activations, 9,250 screen observations, no reconnects, and no issues flagged. The run included all match tabs and both opening and dismissing clearing Info from the map.
- **Verification** The six-map desktop matrix, seeded faction scenarios, four-guest reconnect check, WASM parity tests, and all 108 native tests passed.

## Synchronized action feedback

- [x] At 1280×800, Campus/Base Standard, Microsoft chooses A3 for HQ. Its former alternatives D1 and D3 get a dashed ring for the next placement step. The dashes touch the suit strokes, making the left edge look broken. Leave a gap between the dashed ring and the original suit border.
- [x] At the same placement step, the action rail names Virus above **Place Microsoft**. The seeded first turn belongs to Virus, while placement belongs to Microsoft. Use the setup heading and the placement step to identify the decision until turns begin.
- [x] Microsoft placement can offer an HQ clearing again for the next service. The selected clearing shows its double border but loses the ripple even though it is still a legal target. Show the double border and an outward ripple together when the next step can use the same clearing.

- **Retest** Rendered Microsoft placement at 1280×800. The inactive clearing ring sits outside the suit border, and the placement panel identifies the acting faction below the Setup heading. The March replay verifies that a selected site still ripples when it is available for the second leg.
- **Interrupted pass** The first room reached IBM's job selection at turn 14, revision 104. The checkpoint timed out with no enabled next choice and no connection block. It recorded 310 activations and 5,895 observations without a visual rule violation. Later runs log whether a stopped draft is still loading or has choices in the DOM.
- **IBM checkpoint retest** Restored the first room at revision 104 in the replay harness. The browser offered all three Recruit job choices and highlighted legal map targets after choosing a job.
- **Four-seat retest** After adjusting the dashed border and setup heading, a fresh Campus/Base Standard room reached turn 20 with 508 activations, 9,917 observations, and one successful reconnect. The scripted audit flagged no visual issues. The repeatable-target check was added to verify the combined double border and ripple on the next run.
- [x] A fresh room reached turn 7, revision 50, with Microsoft responding. Activating Pass left the same response on screen without a submission. Direct actions are already enabled from the authority's legal-action list. Send them through the revision-checked submission path immediately. Keep the guided query for actions that need arguments.
- **Pass retest** Restored revision 50 and activated Pass with the keyboard. The browser sent one action request and advanced to revision 51. The seeded battle reconnect test also verifies that Pass sends a single action request.

### Final action feedback run

- **Setup** Fresh Campus, Base deck, Standard room with Microsoft, IBM, GNU, and Virus in four independent Chromium guest sessions. Tested at 1280×800, 1366×768, and 1440×920.
- **Result** Reached the end of turn 20 with 468 button activations, 9,330 screen observations, no reconnects, and no issues flagged.
- **Verification** The desktop feedback fixtures passed synchronized ripples, selected and unavailable borders, two-leg March, reduced motion, and direct Pass after a battle reconnect. The four-guest smoke test passed keyboard placement and seat recovery.
