#!/usr/bin/env bash
set -euo pipefail

repo=$(git rev-parse --show-toplevel)
candidate=${1:-"$repo/web/dist"}
output=${2:-"$repo/web/build/visual-diffs"}
reference_dir=$(mktemp -d)
trap 'git -C "$repo" worktree remove --force "$reference_dir/source" 2>/dev/null || true; rm -rf -- "$reference_dir"' EXIT

git -C "$repo" worktree add --detach "$reference_dir/source" web-ui-pre-react
# CMake stages the legacy UI. The screenshot runner supplies the same WASM
# views and choices to both clients, so the reference needs only static assets.
emcmake cmake -S "$reference_dir/source/web" -B "$reference_dir/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
node "$repo/web/tests/visual-parity.mjs" capture "$reference_dir/screenshots" "$reference_dir/source/web/dist"
node "$repo/web/tests/visual-parity.mjs" compare "$reference_dir/screenshots" "$candidate" "$output"
