#!/bin/sh
# Installs Spyglass @VERSION@ for one user. Run it in a terminal: sh Spyglass-@VERSION@-linux.run
# (--help lists its options). The files are a tar.gz after the last line of this script.
set -eu
unpacked=$(mktemp -d "${TMPDIR:-/tmp}/spyglass.XXXXXX")
trap 'rm -rf "$unpacked"' EXIT
trap 'exit 130' INT TERM
sed '1,/^__FILES__$/d' "$0" | tar xzf - -C "$unpacked"
status=0
sh "$unpacked/install.sh" "$@" || status=$?
exit "$status"
# shellcheck disable=SC2317
__FILES__
