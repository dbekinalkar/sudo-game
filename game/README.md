# SUDO C++ development

See the [game framework design](FRAMEWORK.md) for state ownership, player views, replay, and undo/redo.
See the [SUDO implementation design](SUDO_DESIGN.md) for how the tabletop rules map to software components and delivery milestones.

Use a C++20 compiler, CMake 3.23 or newer, Ninja, and Conan 2 (verified with 2.36). Run the commands below from `game/`. Create a default Conan profile once with `conan profile detect`, or use your existing profile.

## Build and test locally

```sh
conan install . -of build/native -pr:b default -pr:h default -s:h build_type=Debug -s:h compiler.cppstd=20 --build=missing
cmake --preset native-debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build --preset native-debug
ctest --preset native-debug --output-on-failure --no-tests=error
```

The native executable is `build/native/build/Debug/sudo_game` (`sudo_game.exe` on Windows). Add portable game logic to `sudo_game_core` and Catch2 tests to `tests/`. Keep `.hpp` files alongside their corresponding `.cpp` files. Keep platform code in the application target so the same core builds for native and web.

For a standalone build, run:

```sh
cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
```

This writes `build/compile_commands.json`. Use the Conan preset above to provide Catch2 and run the tests.

## Editor and formatting

The repository's `.clang-format` defines the style used by clangd and the standalone formatter. The native configure command above generates a compile database that includes the tests.

Before committing, run `clang-format -i` on every changed `.cpp` and `.hpp` file. For example, from `game/`:

```sh
clang-format -i src/game.cpp src/game.hpp
```

Verify formatting before staging the files.

```sh
clang-format --dry-run --Werror src/*.cpp src/*.hpp tests/*.cpp
```

## Build for the browser

The WASM profile uses Conan to supply Emscripten. Have Python 3 on your path for the SDK and the local web server. Catch2 runs in the native build.

```sh
conan install . -of build/wasm -pr:b default -pr:h ./profiles/wasm --build=missing
cmake --preset wasm-release
cmake --build --preset wasm-release
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/wasm/build/Release
```

Open `http://127.0.0.1:8000/sudo_game.html`. The page loads the generated JavaScript and WebAssembly and prints `SUDO`.
