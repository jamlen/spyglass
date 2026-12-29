# 0004: Check every pull request locally, not with GitHub Actions

- Status: Accepted
- Superseded-by: ADR 0008 (rule 2's .NET steps for Spyglass); ADR 0019 (rule 1)
- Date: 2026-12-13
- Supersedes: ADR 0003 rule 12 and its CI mentions; the CI clause of ADR 0002 rule 3

## Context

ADR 0003 (rule 12) put tests, the protocol drift check and the Windows builds
in GitHub Actions, and ADR 0002 (rule 3) relies on CI to catch drift in the
generated protocol types. This project shouldn't spend the account's GitHub
Actions minutes. The checks still have to happen for every pull request:
they are what keeps the generated code honest and the plugin MSVC-compatible.

Almost everything the CI jobs would have run can already run on the Mac
(ADR 0003, rules 4, 6, 7 and 10). Only the real-MSVC plugin build and running
the companion need Windows.

## Decision

1. **No GitHub Actions workflows.** The repository has no `.github/workflows/`.
2. **`scripts/check.sh` is the definition of "checked".** It runs on the Mac,
   stops at the first failure, and runs:
   - `dotnet format --verify-no-changes` and all .NET tests;
   - a build of every companion project, including `Companion.App`, and a
     `win-x64` publish;
   - the plugin's host tests, and its clang-cl cross-compile;
   - the protocol drift check: regenerate, then `git diff --exit-code`
     (replacing CI in ADR 0002 rule 3).
   It runs against a clean worktree of the commit being checked, so
   uncommitted files can't make it pass.
3. **A pre-push hook runs it.** `scripts/install-hooks.sh` sets
   `core.hooksPath` to `.githooks/`, whose `pre-push` runs `scripts/check.sh`
   and refuses the push if it fails. It is opt-in per clone; skipping it with
   `--no-verify` is a deliberate act that the PR then has to explain.
4. **The result is recorded on the commit.** After a pass, `check.sh` posts
   a `local-check` commit status for the checked commit through the GitHub
   API (`gh api`), which uses no Actions minutes. A PR whose head commit has
   no passing `local-check` hasn't been checked.
5. **The MSVC reference build moves to the PC.** `scripts/check-windows.ps1`
   builds the plugin with MSVC for x86 (Visual Studio Build Tools) and
   publishes the companion. It runs before every release, and on any PR
   that changes the plugin's build or SDK-facing code. The PR says so when
   it has been run.

## Alternatives rejected

- **GitHub Actions on Linux only.** Cheaper than Windows runners, but still
  spends minutes on every push, and the Mac runs the same checks.
- **A self-hosted runner on the Mac or PC.** Keeps the workflow file and costs
  no minutes, but needs the machine on and the runner registered and kept
  up to date, for one developer who is at that machine when pushing anyway.
- **Checks by convention only.** Nothing would show that a PR was checked.
  The hook plus the commit status make it visible.

## Consequences

- Every push to a PR branch takes as long as `check.sh`. The hook keeps that
  cost where the change is made.
- MSVC compatibility is no longer checked on every PR, only by
  `check-windows.ps1` runs. A clang-cl build that MSVC would reject can sit
  on `main` until the next such run.
- ADR 0003 rule 8 (committing the EuroScope SDK files) stands. Its CI reason
  no longer applies, but a fresh clone on either machine still builds without
  a manual step.
- `local-check` can't be made a required status without branch protection,
  which this private repository may not offer on its plan. Until then it is
  a record, not a gate.
