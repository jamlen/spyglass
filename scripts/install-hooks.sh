#!/usr/bin/env bash
# Opts this clone into the pre-push check (ADR 0004, decision 3).
set -euo pipefail
repo=$(git rev-parse --show-toplevel)
git -C "$repo" config core.hooksPath .githooks
echo "Hooks installed: every push now runs scripts/check.sh first."
