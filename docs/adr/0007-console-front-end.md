# 0007: Give Spyglass a console front end before the tray

- Status: Accepted
- Date: 2026-12-14
- Amends: ADR 0003 rule 3 (`Spyglass.App` is not only a WinForms tray app)

## Context

ADR 0003 makes `Spyglass.App`, a WinForms tray app, the only composition
root. Before the tray, the plugin link (ADR 0002) or the browser extension
(ADR 0005) exist, the core needs a way to be driven on the PC: pick an
aircraft by callsign, switch to another, clear the selection, and take and
release the camera. That is enough to build and check the SimConnect adapter,
following by callsign, and the ownership rules (ADR 0001, issue #15) against
the real sim.

## Decision

1. **One executable, one composition root.** `Spyglass.App` stays the only
   place that builds the adapters and hands them to the core. It starts as a
   console app. The tray comes later as another front end in the same
   executable, not as a second program.
2. **The console is a target source.** It implements ADR 0005's
   `ITargetSource`, labelled `console`, so it goes through the same "latest
   selection wins" rule as EuroScope and the browser. Nothing in the core
   knows that a selection was typed.
3. **The console drives the same core inputs as the plugin.** `acquire`,
   `release` and `mode` map onto the inputs that ADR 0002's `command`
   message will drive. Moving the camera to a position is one of those
   inputs too: the plugin will send it when the user drags the camera marker
   (plugin spike finding P4), and ADR 0002's schema gains that message
   then. The console adds no input that the core handles only for it.
4. **Where the camera is and what it aims at are separate.** Selecting a
   target never moves the camera; it only changes what the camera aims at
   from where it already is. Until a position is given, that is wherever the
   sim's camera was when Spyglass acquired it.
5. **The console shows notices, not logs.** It is an `IUserNotice` (ADR 0003
   rule 1): changes of ownership, target and match ("BAW771C: following the
   sim aircraft", "not in the sim"). Logging stays in the file of ADR 0003
   rule 5.
6. **Parsing a typed line is an adapter's job.** The parser lives in the
   console adapter, turns each line into a typed command or a usage error,
   and is tested on the Mac like the other adapters.

## Alternatives rejected

- **A separate test sender over UDP** (ADR 0002, Consequences). It tests the
  core only through the plugin link, so the link has to be built first, and
  it is a second program to keep in step. It is still useful once the link
  exists.
- **A second composition root for the console.** Two places that wire the
  adapters would drift; the front end is the only difference.
- **Waiting for the tray.** A tray menu is a poor way to type callsigns, and
  it would delay checking the SimConnect adapter against the sim.

## Consequences

- `Spyglass.App` is a console executable until the tray lands. Adding the
  tray then decides how the two are chosen (for example a `--console`
  switch).
- The console is the first `ITargetSource`, so following by callsign
  (ADR 0005) is built before either of its other sources.
