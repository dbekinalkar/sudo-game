# SUDO web

This workspace builds the existing C++ game core into one WASM module. The browser and a Cloudflare Worker both run a fixed, public four-seat setup and compare their results. The page is a development check for the future GUI. [Hosting research and multiplayer design](../design/web/HOSTING.md).

See the [web interface specification](../design/web/DESIGN.html) for the browser layouts, guest lobby, and multiplayer action flows.

See the [web development TODO](TODO.md) for milestones and release checks.

## Run locally

Use CMake, Ninja, an activated Emscripten SDK, and Node.js 22.19 or newer. The repository's [WASM Conan profile](../game/profiles/wasm) supplies Emscripten. If using that profile, source its generated `game/build/wasm/build/Release/generators/conanbuild.sh` in your build shell. If the SDK cannot find Python on NixOS, set `EMSDK_PYTHON` to an installed Python 3 executable.

From the repository root, build the core and stage the SPA assets.

```sh
emcmake cmake -S web -B web/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build web/build
```

Open a separate shell with your current Node.js on the path. From `web/`, run the local Worker.

```sh
npx --yes wrangler@4.177.0 dev --ip 127.0.0.1 --port 8787
```

Open [the local check](http://127.0.0.1:8787). It reports whether the browser and Worker agree on the starting seat, remaining deck size, and four public hand counts.

With Wrangler running, run `node tests/smoke.mjs` from `web/` to check the served WASM binary, the Worker result, and SPA and API routing. Generated assets go in `web/dist/`.
