# 0006: Name the companion app Spyglass

- Status: Accepted
- Superseded-by: ADR 0008 (the project names in rule 2); ADR 0017 (the repository keeping its name)
- Date: 2026-12-14
- Supplements: ADR 0003 (repository layout and project names)

## Context

The earlier ADRs call the C# app "the companion", because it started as the
EuroScope plugin's helper. It now takes its target from other sources too
(ADR 0005), and gets a console of its own, so it needs a name that doesn't
depend on the plugin.

## Decision

1. **The app is named Spyglass.** In ADRs 0001–0005, "the companion" means
   Spyglass. Those ADRs are not edited.
2. **The code follows the name.** ADR 0003's `companion/` is `spyglass/`, and
   its projects are `Spyglass.*` instead of `Companion.*`. For example,
   `Companion.Core` is `Spyglass.Core`, and `Companion.SimConnect` will be
   `Spyglass.SimConnect`.
3. **The frozen spike keeps its wording.** It stays as it was when it
   produced its findings.

## Alternatives rejected

- **Vantage.** "Vantage point" already names the camera viewpoints (ADR 0002's
  `vantages` message, the per-airport config), so the app's name and that
  domain term would collide in code such as `Vantage.Core.VantagePoint`.

## Consequences

- The name may still change. A later rename is the same mechanical change:
  folder, project and namespace names, plus a new ADR like this one.
- The repository keeps its name, `euroscope-camera-control`.
