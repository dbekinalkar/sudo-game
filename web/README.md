# SUDO web

SUDO runs guest matches for two to four players. The browser renders a seat-specific view. A Cloudflare Worker and a SQLite-backed Durable Object run the authoritative C++ rules as WASM and persist accepted actions. [Hosting research and multiplayer design](../design/web/HOSTING.md).

See the [web interface specification](../design/web/DESIGN.html) for the browser layouts, guest lobby, and multiplayer action flows.

See the [web development TODO](TODO.md) for milestones and release checks.

## Run locally

Use CMake, Ninja, an activated Emscripten SDK, and Node.js 22.19 or newer. Install the repository's [WASM Conan profile](../game/README.md#build-for-the-browser) to generate the SDK activation script.

From any directory inside the repository, use absolute paths to build the core and stage the SPA assets. `direnv exec` loads the selected directory's environment and keeps your current working directory.

```sh
sudo_repo="$(git rev-parse --show-toplevel)"
direnv allow "$sudo_repo" &&
  SUDO_CONAN_PROFILE=wasm direnv exec "$sudo_repo" emcmake cmake \
    -S "$sudo_repo/web" -B "$sudo_repo/web/build" -G Ninja -DCMAKE_BUILD_TYPE=Release &&
  SUDO_CONAN_PROFILE=wasm direnv exec "$sudo_repo" cmake --build "$sudo_repo/web/build"
```

Direnv sources the WASM Conan script for these commands and sets `EMSDK_PYTHON` to the local uv environment. To build without direnv, go to the repository root and source `game/build/wasm/build/Release/generators/conanbuild.sh` in the build shell, then run the commands below. Set `EMSDK_PYTHON` to a Python 3 executable if the SDK cannot locate Python.

```sh
emcmake cmake -S web -B web/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build web/build
```

Open a separate shell with your current Node.js on the path. From `web/`, run the local Worker.

```sh
npx --yes wrangler@4.177.0 dev --ip 127.0.0.1 --port 8787
```

Open [SUDO](http://127.0.0.1:8787) and create a guest room. Set the player count, map, deck, setup mode, and factions before sharing the invite. Each player should open it in a separate browser profile or browser context, claim a seat, and mark ready. The host starts once all seats are ready.

Refresh or reopen the invite in the same browser profile to resume your seat. Seats stay claimed for the life of the room. Tabs in the same profile share a seat and a stale tab must resync before acting. Room membership expires seven days after creation. Keep the host browser's guest session to start an existing lobby.

Three- and four-seat web matches currently use Campus. Two-seat matches offer all six maps. Advanced draft supports three and four seats. The game exposes only the combinations tracked by the [core roadmap](../game/TODO.md).

Use the board or node list to inspect clearings and select highlighted targets. The server supplies legal choices at each step. The turn strip shows who is acting. The faction turn sheet previews Init, Run, and Sync, and the IBM queue identifies the job that opened a response. Open the info buttons for rules beside the current choice. **Latest result** links to affected clearings and the matching entry in your log. **Feedback settings** lets you change motion, enable sound, adjust volume, and preview each cue. Use **Hand** to read card effects, **Players** to inspect public boards, and **Log** for your seat's transcript. The [WASM setup check](http://127.0.0.1:8787/preview.html) still compares the public four-seat preview in the browser and Worker.

## Verify

With Wrangler running, run these commands from `web/`. Generated assets go in `web/dist/`.

```sh
node tests/smoke.mjs
node tests/rooms.mjs
node tests/choices.mjs
node tests/feedback.mjs
node tests/faction-choices.mjs ../game/build/native/build/Debug/sudo_game
node tests/replay.mjs ../game/build/native/build/Debug/sudo_game
```

The replay check uses the built native executable and Python 3. Set `PYTHON` if the interpreter has another name. It compares native and WASM logs across seeded victories, then checks restore, content, and visibility.

For browser verification, install Playwright Core locally with `npm install --no-save --no-package-lock playwright-core` and set `CHROMIUM_PATH` to your Chromium executable.

```sh
node tests/browser.mjs
node tests/browser-replay.mjs http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
```

The first browser check uses the local Worker with four guest sessions. The second pins fixture seeds through a test WASM instance. It covers crowded and variant maps, an IBM turn through battle reconnect, private keep-three, and victories. Set `SUDO_GUIDED_ONLY=1` to run the desktop design checks without the victory replays.

Run the desktop faction samples and their conditional branches with the same Worker and Chromium setup.

```sh
SUDO_FACTION_SAMPLES=1 SUDO_GUIDED_ONLY=1 node tests/browser-replay.mjs http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
SUDO_TRIAL=all node tests/browser-replay.mjs http://127.0.0.1:8787 ../game/build/native/build/Debug/sudo_game
```

Set `SUDO_TRIAL` to one fixture name, such as `wormTrim`, for a targeted rerun. See the [playtest ledger](PLAYTEST.md) for the coverage matrix, defect reruns, and audio measurements.

To verify durable storage, run `tests/rooms.mjs` with the Worker URL, `save`, and a temporary path outside the repository. Restart Wrangler with the same persistence directory, then run the same command with `restore`. Remove the temporary file after the check because it contains test session cookies.
