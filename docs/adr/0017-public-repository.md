# 0017: Publish Spyglass from a new repository, without the EuroScope and MSFS SDK files

- Status: Proposed
- Date: 2026-12-28
- Supersedes: ADR 0001's consequence that the spike stays in the repository;
  ADR 0003 rule 8; ADR 0006's consequence that the repository keeps its name

## Context

Testers need somewhere to download Spyglass, and the browser extension's store
listing needs a public page. The repository was private, and its history holds
the EuroScope plugin SDK and MSFS's SimConnect files. EuroScope's come with no
licence we could find. Microsoft's terms bar sharing its SDK, except for
"distributable code" that they don't list.

Taking the files off `main` leaves them in old commits. Rewriting the history
leaves them in the commits of closed pull requests, which GitHub keeps.

## Decision

1. **Spyglass moves to a new repository, `spyglass`**, which starts with one
   commit. The old one, `euroscope-camera-control`, stays private. Issue and
   pull request numbers written before this ADR are the old repository's.
2. **The EuroScope and SimConnect SDK files are never committed.** The Windows
   builds take EuroScope's from `~/.euroscope-sdk`, or the folder
   `EUROSCOPE_SDK_DIR` names, and stop with `[SDK-MISSING]` if a file isn't
   there. They no longer need SimConnect's (ADR 0018).
3. **The X-Plane SDK stays committed.** Its licence allows it.
4. **Spyglass is under the MIT licence**, which suits the libraries built into
   it.
5. **The spikes' code stays behind.** Spyglass doesn't use it. What the spikes
   found is in [`docs/spike-findings.md`](../spike-findings.md), under the
   numbers the other ADRs cite; their paths under `spike/` are the old
   repository's.

## Alternatives rejected

- **Making the old repository public.** Its old commits would publish the SDK
  files, whatever `main` holds.
- **The GPL.** EuroScope and SimConnect are closed, so linking to them would
  need an exception written into the licence.

## Consequences

- A fresh clone builds for Mac and Linux as it is, but not for Windows until
  the SDK files are copied in once.
- Whether an installer may carry `SimConnect.dll` isn't settled, so ADR 0018
  replaces it.
