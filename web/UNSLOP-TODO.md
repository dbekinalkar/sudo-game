# Four-player desktop audit

This audit uses the unslop skill by Damir Sokolovsky ([@heydamir](https://x.com/heydamir), CC BY 4.0). The board is a printed network diagram with compact controls. Suit and faction colors carry game information, and moving pieces are the main visual feedback.

## Pass 1

- **Setup** Campus, Base deck, Standard placement. Four independent Chromium guest sessions for Microsoft, IBM, GNU, and Virus at 1280×800, 1366×768, and 1440×920.
- **Live run** Reached turn 5 with 126 button presses and 2,639 observations across four seats. The runner stalled while waiting for controls. A fresh run records the last command, revision, and choice index so the failure can be reproduced.
- **Visual replay** Checked the seeded Microsoft Build step at 1280×800 in Chromium. This reproduced two clarity issues separate from the live-run timeout.

## Issues

- [ ] **Build help covers adjacent choices.** Microsoft, seat 1, round 2 turn 3, Campus/Base seeded replay 42. Open the Build Server information popup. Expected the popup beside the rail so the service choices remain visible. It opens over Build Server and Deployment Server.
- [ ] **Board hand clips the card name at rest.** Same replay and seat. Expected the exposed portion of each card to include its whole name line. The strip cuts into the name line while the suit is fully readable.
