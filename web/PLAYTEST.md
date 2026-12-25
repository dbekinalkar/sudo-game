# Desktop playtest ledger

Use the [interface guidelines](../design/web/INTERFACE-GUIDELINES.md) as the acceptance checklist. Record what happened in the browser, and link to a native or WASM fixture when it establishes the expected rule. Each row should name the first revision that reproduces a failure and the rerun that confirms the fix. Use synthetic accounts and seeded fixtures without recording session cookies or private data from live games.

## Coverage matrix

| Faction | Setup | Init | Run | Sync | Conditional or nested paths |
| --- | --- | --- | --- | --- | --- |
| Microsoft | Guided placement | Collect and allocate scarce licenses | Compile, issue, build, march, battle | Draw, discard | System Restore response after Clean Install; ordered battle effects |
| IBM | Guided corner and operator comparison | Submit, Cold Start | Compile, Pass compile, ordered jobs, nested battle | Score/draw, finish | System ABEND, operator replacement, reconnect during counter |
| GNU | Guided Repo setup | Distribute, Clean Install | Train and advance Run | Move, organize, draw, discard | Copyleft payment and reveal, simultaneous responses, Repo trim |
| Worm | Guided Thief, Recycler, and Ranger setup | Hop, refresh | Aid, Steal, Salvage, compile, Terminate, Hideout, Scan, subroutine, move | Draw, discard, trim inventory, finish | Module damage and profile-specific actions |
| Virus | Guided corner and suit | Target/Log transition, convert | Store, Infect, Replicate | Return revealed cards, compile or pass, draw | Exposure, Samples, and an opposing System Restore response |

The guided browser pass uses Campus/Base with seed 42 for two seats and seed 56 for four. It drives normal controls through each sampled turn and checks the current step, all three phase headings, a readable accepted result, reduced motion, and the absence of a typed command field. The conditional samples use the seeded [faction fixtures](tests/faction-scenarios.mjs), mostly seed 42. Seed 703 exercises IBM compilation and ordered battle effects, seed 4 exercises Virus compilation, and seed 3 exercises Worm capacity overflow. The GNU Repo trim and Worm capacity fixtures replay accepted history to reach the target prompt, then use browser controls. Automatic steps surface through their results and next prompts. The matrix records sampled paths. Expansion factions remain outside this roster.

## Breakage and reruns

| Fixture and revision | Step and viewer | Expected | Observed | Fix and rerun |
| --- | --- | --- | --- | --- |
| Ranger, seed 42, revision 10 | Worm Run, seat 2 | Hideout may finish Run without choosing modules | Engine accepted the empty selection, but the guided action had no confirmation | Include the zero-module option. The legal-choice check and Ranger browser rerun accept it. |
| Recycler, seed 42, revision 9 | Worm Run, seat 2 | The Worm pawn at B3 can supply the compilation piece | The card had no legal option in the UI, although the native command compiled | Include the pawn's clearing in compilation candidates. The legal-choice check and Recycler browser rerun accept card 8 at B3. |
| IBM ABEND and Ranger, seed 42, revisions 24 and 12 | Sync, seat 2 | Stop the fixture after Sync has already advanced the turn | The trial script tried an extra End command and correctly received a turn error | Remove the duplicate steps. The legal-choice checks and both browser reruns complete. |
| IBM compile, seed 703, revision 16 | Microsoft battle, seat 1 | Choose the affected opponent before confirming | The trial used the CLI's implicit defender; the web picker requires an explicit seat | Select seat 2 in the fixture. The legal-choice check and IBM browser rerun complete. |
| Worm refresh, seed 42, revision 7 | Worm Run, seat 2 | Scan before running a subroutine and refreshing modules next turn | The core accepted Scan in native rule tests, but the shared command parser did not implement the advertised `scan` command | Route `scan` to `WormScan`. The browser run reaches the next turn's refresh prompt. |
| Thief, seed 42, revision 9 | Worm Run, seat 2 | Steal should submit from its action button | The UI submitted directly, while the browser driver waited for a confirmation | Treat Steal and Scan as direct actions in the driver. The Thief rerun completes. |
| Desktop feedback controls | Motion select | The select can be found by its accessible label | Option text was included in the implicit label | Add an explicit name. The browser now sets and restores the preference. |
| Desktop IBM queue, seed 42 | Move, log, and battle reconnect | Both the acting and observing seats see a fresh result and can recover it from the log | A fixture advanced before the observer had received the preceding revision | Wait for each relevant revision. The rerun observes movement and dice motion, follows the result link, and checks that reconnect plays no old motion. |

Board checks covered all six maps at 1440 px and Campus and Outage at 1280 px. They exercised route clearance, crowded clearings, a landmark, and the keyboard node list. The guided run also opened contextual help during an IBM job draft before completing the job. The browser driver verifies the controls and visible results. A walkthrough with a player new to IBM is pending.

## Playback checks

| Cue | Active RMS at full slider | True peak |
| --- | ---: | ---: |
| Response | −24.00 dBFS | −9.2 dBTP |
| Move or placement | −24.00 dBFS | −10.2 dBTP |
| Battle | −24.00 dBFS | −10.0 dBTP |
| Match complete | −24.00 dBFS | −8.8 dBTP |

The one-voice mixer suppresses overlapping cues and starts muted. The default gain when enabled is 28%, about −11.1 dB below the full slider. The buffer test checks active RMS and sample peaks. FFmpeg measured the true peaks above. Chromium checks gesture-gated playback, persistence, mute, and silent reload. Physical listening on headphones and speakers is pending. In **Feedback settings**, enable sounds, leave the volume at its default, and use **Play sample** to audition each cue at a fixed output setting.
