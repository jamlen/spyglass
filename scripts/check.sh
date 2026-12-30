#!/usr/bin/env bash
# The definition of "checked" (ADR 0004). Checks one commit (default HEAD) in a clean
# worktree, so uncommitted files can't make it pass. Each part of the repository adds its
# section here when it lands; a missing section means that part doesn't exist yet.
#
# Usage: scripts/check.sh [<commit>]
set -euo pipefail

repo=$(git rev-parse --show-toplevel)
sha=$(git -C "$repo" rev-parse --verify "${1:-HEAD}^{commit}")
markers="$(git -C "$repo" rev-parse --path-format=absolute --git-common-dir)/local-check"
work=$(mktemp -d "${TMPDIR:-/tmp}/local-check.XXXXXX")

cleanup() { git -C "$repo" worktree remove --force "$work" >/dev/null 2>&1 || rm -rf "$work"; }
trap cleanup EXIT

step() { printf '\n== %s\n' "$*"; }

echo "Checking $sha"
git -C "$repo" worktree add --detach --quiet "$work" "$sha"

step "scripts: shellcheck"
shellcheck "$work"/scripts/*.sh "$work"/protocol/generate.sh "$work"/installer/build.sh "$work"/installer/linux/*.sh \
  "$work"/installer/mac/{uninstall.sh,launch,app/preinstall,x-plane/postinstall} "$work"/.githooks/pre-push

step "protocol: generated types match the schema"
"$work"/protocol/generate.sh --check

step "website: build"
node "$work/site/build.mjs"

cd "$work/browser"
step "browser: install"
npm ci --no-audit --no-fund >/dev/null
step "browser: type check"
npm run --silent typecheck
step "browser: test"
npm test --silent
step "browser: build"
npm run --silent build

cd "$work/ui"
step "window's page: install"
npm ci --no-audit --no-fund >/dev/null
step "window's page: type check"
npm run --silent typecheck
step "window's page: test"
npm test --silent
step "window's page: build"
npm run --silent build

cd "$work/streamdeck"
step "Stream Deck plugin: install"
npm ci --no-audit --no-fund >/dev/null
step "Stream Deck plugin: type check"
npm run --silent typecheck
step "Stream Deck plugin: test"
npm test --silent
step "Stream Deck plugin: build"
npm run --silent build

cd "$work/spyglass"
step "spyglass: format"
dotnet format Spyglass.slnx --verify-no-changes
step "spyglass: build"
dotnet build Spyglass.slnx -c Release --nologo -v quiet
step "spyglass: test"
dotnet test Spyglass.slnx -c Release --no-build --nologo

step "spyglass: C++ format"
find rig session sim adapters app label overlay window msfs/client msfs/core msfs/simconnect xplane/core xplane/plugin euroscope tests \( -name '*.h' -o -name '*.cpp' -o -name '*.mm' \) \
  -exec clang-format --dry-run --Werror {} +
step "spyglass: C++ host tests (sanitized)"
cmake -S . -B build/host -G Ninja -DSPYGLASS_SANITIZE=ON >/dev/null
cmake --build build/host
build/host/tests/spyglass_tests
step "spyglass: C++ Windows x64 cross-compile"
cmake -S . -B build/win-x64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-windows-x64.cmake -DCMAKE_BUILD_TYPE=Release -DSPYGLASS_TESTS=OFF >/dev/null
cmake --build build/win-x64
step "spyglass: C++ Windows x86 cross-compile (EuroScope plugin)"
cmake -S . -B build/win-x86 -G Ninja -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-windows-x86.cmake -DCMAKE_BUILD_TYPE=Release -DSPYGLASS_TESTS=OFF >/dev/null
cmake --build build/win-x86
step "spyglass: C++ Linux x64 cross-compile"
cmake -S . -B build/linux-x64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-linux-x64.cmake -DCMAKE_BUILD_TYPE=Release -DSPYGLASS_TESTS=OFF >/dev/null
cmake --build build/linux-x64
step "spyglass: C++ Mac build (Apple silicon and Intel)"
cmake -S . -B build/mac -G Ninja -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 -DCMAKE_BUILD_TYPE=Release -DSPYGLASS_TESTS=OFF >/dev/null
cmake --build build/mac
step "installers: Windows (what goes in it, unless ISCC is set), Linux and Mac"
"$work"/installer/build.sh windows build/win-x64 build/win-x86
"$work"/installer/build.sh linux build/linux-x64
"$work"/installer/build.sh mac build/mac

mkdir -p "$markers"
touch "$markers/$sha"
printf '\nlocal-check passed: %s\n' "$sha"
