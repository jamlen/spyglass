#!/usr/bin/env bash
# Records a passed check on GitHub as a `local-check` commit status (ADR 0004, decision 4).
# The status can only be posted once the commit is on GitHub, so this waits for it; the
# pre-push hook runs it in the background for that reason. Uses the GitHub API, not Actions.
#
# Usage: scripts/post-local-check.sh <commit> [--wait <seconds>]
set -euo pipefail

repo=$(git rev-parse --show-toplevel)
cd "$repo"
sha=$(git rev-parse --verify "${1:?usage: post-local-check.sh <commit> [--wait <seconds>]}^{commit}")
wait_s=0
if [ "${2:-}" = "--wait" ]; then wait_s=${3:?--wait needs a number of seconds}; fi
marker="$(git rev-parse --path-format=absolute --git-common-dir)/local-check/$sha"

if [ ! -f "$marker" ]; then
    echo "[CHECK-POST-1] $sha has no passed check; run scripts/check.sh $sha first" >&2
    exit 1
fi

deadline=$(( $(date +%s) + wait_s ))
until gh api "repos/{owner}/{repo}/commits/$sha" --silent 2>/dev/null; do
    if [ "$(date +%s)" -ge "$deadline" ]; then
        echo "[CHECK-POST-2] $sha is not on GitHub; push it, then run scripts/post-local-check.sh $sha" >&2
        exit 1
    fi
    sleep 5
done

gh api "repos/{owner}/{repo}/statuses/$sha" --silent \
    -f state=success -f context=local-check -f description="scripts/check.sh passed"
echo "local-check status posted for $sha"
