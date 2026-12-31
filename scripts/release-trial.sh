#!/usr/bin/env bash
# Prints the id of a finished trial build of the given commit whose files a release can use, or nothing if there is none
# (ADR 0019 rule 2). A trial is release.yml run by hand on main or a release/ branch.
#
# Usage: GH_TOKEN=... GITHUB_REPOSITORY=<owner>/<repository> scripts/release-trial.sh <commit>
set -euo pipefail

commit=$1
# Every artifact the draft release is made from, as release.yml names them, in alphabetical order.
wanted="release-extension release-mac-linux release-streamdeck release-windows"

runs=$(gh api "repos/$GITHUB_REPOSITORY/actions/workflows/release.yml/runs?event=workflow_dispatch&status=success&head_sha=$commit" \
  --jq '.workflow_runs[] | select(.head_branch == "main" or (.head_branch | startswith("release/"))) | .id')
for run in $runs; do
  kept=$(gh api "repos/$GITHUB_REPOSITORY/actions/runs/$run/artifacts?per_page=100" \
    --jq '[.artifacts[] | select(.expired | not) | .name | select(startswith("release-"))] | unique | join(" ")')
  if [ "$kept" = "$wanted" ]; then
    echo "$run"
    exit 0
  fi
done
