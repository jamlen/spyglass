#!/usr/bin/env bash
# Prints the version HEAD builds, having checked that it can be released (ADR 0019): the browser extension has the
# same version as the rest and, given a tag, the tag is v<version> and HEAD is on main or a release/ branch.
#
# Usage: scripts/release-version.sh [<tag>]
set -euo pipefail
cd "$(dirname "$0")/.."

fail() { echo "[$1] $2" >&2; exit 1; }

tag=${1:-}
version=$(sed -n 's/^project(Spyglass VERSION \([0-9.]*\) .*/\1/p' spyglass/CMakeLists.txt)
extension=$(sed -n 's/^  "version": "\(.*\)",$/\1/p' browser/static/manifest.json)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail REL-VERSION "no version such as 1.2.3 in spyglass/CMakeLists.txt: '$version'"
[ "$extension" = "$version" ] ||
  fail REL-VERSION "browser/static/manifest.json has version '$extension', and spyglass/CMakeLists.txt '$version'"

if [ -n "$tag" ]; then
  [ "$tag" = "v$version" ] || fail REL-TAG "the tag is $tag, but this commit is version $version"
  [ -n "$(git for-each-ref --contains HEAD refs/remotes/origin/main refs/remotes/origin/release/)" ] ||
    fail REL-BRANCH "$tag isn't on main or a release/ branch"
fi
echo "$version"
