# SUDO web

SUDO runs guest matches for two to four players. The browser renders a seat-specific view. A Cloudflare Worker and a SQLite-backed Durable Object run the authoritative C++ rules as WASM and persist accepted actions.

See the [web interface specification](../design/web/DESIGN.html) for the browser layouts, guest lobby, and multiplayer action flows.

## Run locally

Use CMake, Ninja, an activated Emscripten SDK, and Node.js 22.19 or newer. Install the repository's [WASM Conan profile](../game/README.md#build-for-the-browser) to generate the SDK activation script.

From any directory inside the repository, use absolute paths to build the core and stage the SPA assets. `direnv exec` loads the selected directory's environment and keeps your current working directory.

```sh
sudo_repo="$(git rev-parse --show-toplevel)"
npm ci --prefix "$sudo_repo/web"
npm ci --prefix "$sudo_repo/web/activity"
npm ci --prefix "$sudo_repo/web/client"
direnv allow "$sudo_repo" &&
  SUDO_CONAN_PROFILE=wasm direnv exec "$sudo_repo" emcmake cmake \
    -S "$sudo_repo/web" -B "$sudo_repo/web/build" -G Ninja -DCMAKE_BUILD_TYPE=Release &&
  SUDO_CONAN_PROFILE=wasm direnv exec "$sudo_repo" cmake --build "$sudo_repo/web/build"
```

Direnv sources the WASM Conan script for these commands and sets `EMSDK_PYTHON` to the local uv environment. To build without direnv, go to the repository root and source `game/build/wasm/build/Release/generators/conanbuild.sh` in the build shell, then run the commands below. Set `EMSDK_PYTHON` to a Python 3 executable if the SDK cannot locate Python.

```sh
npm ci --prefix web
npm ci --prefix web/activity
npm ci --prefix web/client
emcmake cmake -S web -B web/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build web/build
```

Open a separate shell with your current Node.js on the path. From `web/`, run the local Worker.

```sh
npx --no-install wrangler dev --ip 127.0.0.1 --port 8787 --var LOCAL_GUEST_HOSTS:true
```

Open [SUDO](http://127.0.0.1:8787) and choose **Create room** as a guest. Set the player count, map, deck, setup mode, and factions, then copy the invite. Each guest opens it in a separate browser profile or browser context, claims a seat, and marks ready. The host starts once all seats are ready. The guest host flag applies to the loopback development server. Staging requires approved Discord accounts, and production guests can join by invite.

For play across different schedules, enable **Asynchronous play** in the lobby settings before starting. SUDO automatically passes the Interrupt and Counter prompts when the responding player has no legal Interrupt or alternative response. Other battle decisions still wait for the player. SUDO remembers the last revision shown to each seat and replays recent missed moves when the player returns. Signing in to the same Discord account carries that position across devices. **Skip replay** jumps to the current board.

Room updates use WebSockets by default. Actions and seat-specific views still use HTTP. If the connection drops, the client retries the socket and fetches a fresh view when it reconnects. The standalone site and Discord Activity have separate server switches, `ROOM_WEBSOCKETS` and `ACTIVITY_WEBSOCKETS`. Setting one to `false` disables live updates on that surface.

For persistent local setup, add `LOCAL_GUEST_HOSTS=true` to the ignored `web/.dev.vars` file and omit the `--var` flag. [Wrangler local variables](https://developers.cloudflare.com/workers/configuration/secrets/#local-development-with-secrets)

Refresh or reopen the invite in the same browser profile to resume your seat. Seats stay claimed for the life of the room. Tabs in the same profile share a seat and a stale tab must resync before acting. Room membership expires seven days after creation. Keep the host browser's guest session to start an existing lobby.

When Discord sign-in is enabled, choose **Account → Sign in with Discord**. You can sign in before joining a room, or sign in as a guest to link your existing seats on first use. During a match, find **Account** in **Help**. To recover a seat on another device, open the same invitation and sign in with the same Discord account.

All six maps support two to four players. Advanced draft is available at each seat count when the eligible faction pool meets the setup rules. The lobby shows placement options and any required roster changes.

Choose clearings, off-grid regions, and defenders directly on the board or in its keyboard-accessible node list. A yellow border marks legal targets. The action panel explains each step and offers card, quantity, and confirmation controls. During Microsoft’s March, the first move plays on the board before you choose a second move or confirm. The preview is visible only to you and Back or Cancel can undo it before submission.

**Turn sheet** previews Init, Run, and Sync. **IBM queue** identifies the current job. A job marked **Triggers SYSTEM ABEND** resolves the penalty and opens operator replacement when selected.

The map shows clearing tokens and recent action highlights. Open a clearing’s **Info** button for details, or use **Log** for the full action history. Open a card from the board hand strip for its compile cost and effect. Use **Players** for public counts and faction tracks, and **Modules** for market stock and ownership. Click **Sound muted** to enable cues. **Feedback settings** lets you change motion, adjust volume, and preview each cue. The [local WASM setup check](http://127.0.0.1:8787/preview.html) compares the four-seat preview in the browser and Worker.

**My rooms** lists your active rooms and matches. Room creation and seat claims add the room automatically. For a seat claimed before this feature, reopen the original invite once to add it to the list. Signing in opens **My rooms** as your home. **Public lobbies** currently accepts invite links.

## Launch from Discord chat

Run `/sudo` in a Discord channel or DM where the Activity app is available. Discord opens the Activity and SUDO posts an invitation in the chat. Other players can choose **Join SUDO** to open the same Activity in Discord or **Open in browser** to go directly to the match.

The invitation shows a live lobby image with Discord avatars, usernames, open seats, ready status, and the match settings. When the match starts, SUDO updates the same message with the scoreboard. When the match starts and whenever the turn or required responder changes, SUDO mentions the player it is waiting for. Live images require the app's bot to have **View Channel**, **Send Messages**, and **Attach Files**. With a slash-command-only install, SUDO can still post a basic invitation. [Discord server installation](https://docs.discord.com/developers/quick-start/getting-started#installing-your-app)

Use **Share** during a match to post a PNG of the compact scoreboard through Discord’s share dialog. The image contains SUDO, the turn count, factions, player names, and VP. On mobile, use **Save image** to share or save the PNG using your device.

For a deployment with the Activity enabled, set `DISCORD_INTERACTIONS_PUBLIC_KEY` to the app's public key and configure its Interactions Endpoint URL to point to the Worker's `/api/v1/discord/interactions` route. Register `sudo` as a `CHAT_INPUT` command for the app's enabled installation contexts. [Discord interaction setup](https://docs.discord.com/developers/interactions/overview)

## Verify

After building, run the TypeScript and integration checks from `web/`. The CMake build checks the browser modules and emits JavaScript into `web/dist/`.

```sh
npm run typecheck:tools
npm run typecheck:tests
npm run typecheck:worker
```

Start Wrangler locally for the smoke and room tests.

```sh
node tests/smoke.mts
node tests/rooms.mts
node tests/choices.mts
node tests/feedback.mts
node tests/faction-choices.mts ../game/build/native/build/Debug/sudo_game
node tests/replay.mts ../game/build/native/build/Debug/sudo_game
```

The replay check uses the built native executable and Python 3. Set `PYTHON` if the interpreter has another name. It compares native and WASM logs across seeded victories, then checks restore, content, and visibility.

The web lockfile includes Playwright Core and Wrangler. To run browser checks with your local Chromium, set `CHROMIUM_PATH` to its executable.

```sh
node tests/browser.mts
SUDO_AUDIT_EXPANSION=1 node tests/browser-audit.mts http://127.0.0.1:8787
SUDO_AUDIT_ROSTER=botnet,swarm,scale,bears node tests/browser-audit.mts http://127.0.0.1:8787
SUDO_AUDIT_ROSTER=microsoft,aws,worm,worm-two node tests/browser-audit.mts http://127.0.0.1:8787
node tests/browser-replay.mts http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
SUDO_EXPANSION_REPLAY=1 node tests/browser-replay.mts http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
```

The four-player audit uses the local Worker and regular browser controls through a win or turn 20. After each accepted action it visits every match tab in all four sessions, compares public player summaries and module ownership, and checks each hand against its seat-scoped view. Run it without roster flags for Microsoft, IBM, GNU, and Virus. Use the three rosters above to cover the remaining factions and the second Worm seat. Set `SUDO_AUDIT_SCREENSHOTS` to a private local directory to capture the first turn of each faction. These images can contain private hands and logs.

The replay check uses seeded WASM fixtures for variant maps, IBM battle reconnect, private keep-three, and victories. Set `SUDO_GUIDED_ONLY=1` to omit victory replays. The expansion replay covers both setup modes at two to four seats, expansion factions, Worm abilities, and shared defense, Constellation, Transit, and Lease fixtures. Set `SUDO_EXPANSION_CASE=interactions` to run only those native interaction fixtures.

For a resumable audit, launch Wrangler with `--persist-to` pointing to a private temporary directory. Set `SUDO_AUDIT_STATE` to a file in that directory before running the audit. Rerun with the same Worker URL, storage directory, roster, and checkpoint file to continue a stopped run. The runner checks any action that reached the Worker before the interruption, then continues from that revision. The file contains guest session cookies. Keep it outside the checkout and delete the temporary directory after the audit.

Run the desktop faction samples and their conditional branches with the same Worker and Chromium setup.

```sh
SUDO_FACTION_SAMPLES=1 SUDO_GUIDED_ONLY=1 node tests/browser-replay.mts http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
SUDO_TRIAL=all node tests/browser-replay.mts http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
```

Set `SUDO_TRIAL` to one fixture name, such as `wormTrim`, for a targeted rerun.

To verify durable storage, run `tests/rooms.mts` with the Worker URL, `save`, and a temporary path outside the repository. Use `save-expansion` for the expansion roster. Restart Wrangler with the same persistence directory, then run the same command with `restore`. Remove the temporary file after the check because it contains test session cookies.

### Verify visual parity

Port the existing SUDO markup, palette, assets, spacing, and interaction states into React components. Use shared primitives for behavior where they fit the existing design. Keep default component styling and global CSS resets from changing the rendered game.

Build the candidate from the checkout you want to compare using **Run locally** above. From the repository root, run:

```sh
git fetch origin tag web-ui-pre-react
SUDO_CONAN_PROFILE=wasm direnv exec . bash web/tests/compare-ui.sh
```

The test stages `web-ui-pre-react` in a temporary detached worktree and compares it with the candidate in `web/dist`. Both renders use identical synthetic WASM state, browser, fonts, dimensions, and reduced-motion settings. Chromium uses grayscale text antialiasing for these captures so display-specific RGB fringes do not affect the check. The default check allows up to 256 one-level rounding differences per screen, with up to 16 of those pixels varying by two levels. At visible edges only, it allows up to 512 rounding pixels, with up to 32 varying by two levels. Stronger variation is limited to 64 changed pixels, with up to 24 varying by more than one level. Changes above four levels must touch a high-contrast edge in the reference. Set `SUDO_VISUAL_STRICT=1` to require an exact pixel match. Failures write expected, actual, and highlighted diff images to `web/build/visual-diffs`. The script also checks that module help opens and returns focus after Escape.

The [saved reference screenshots](tests/visual-baseline/) cover desktop and phone guest entry, notifications, lobby settings, setup and legal targets, Board and clearing Info, feedback settings, Hand, Turn sheet, Players, Worm, Modules and Info, Log, and Help. CI recreates the baseline in the same environment as the candidate. The historical phone Hand comparison uses a 430-pixel viewport for the two-column card details. The browser suite checks stacked details on a narrower phone and verifies that cycling keeps the hand at a consistent height. The historical Worm screenshot compares the public summary. The browser replay checks equal rack heights in the updated inventory. Use the live browser checks above for game actions, reconnect, and privacy alongside the pixel comparison.

### React component checks

From the repository root:

```sh
npm --prefix web/client run lint
npm --prefix web/client run format
npm --prefix web/client test
npm --prefix web/client run storybook
```

Build the WASM and site assets before starting Storybook. Storybook uses seeded match snapshots from the WASM engine, plus the game's styles and assets. Open **SUDO → Game states** for seeded faction panels and edge cases, including Copyleft’s GNU and bystander logs, IBM’s blocked job, and the private keep-three picker. In **Phone hand · Cycle cards**, tap a card corner, swipe left or right, or use the arrow keys to cycle through a seeded hand. Use **Modules · Microsoft and IBM ownership**, the **Worm** inventory examples, and the **GNU** Source card examples to compare ownership, damage, and what other factions can see. These fixtures let you inspect controls and select options without submitting game actions. Use `storybook:build` to export the stories to `web/build/storybook`.
