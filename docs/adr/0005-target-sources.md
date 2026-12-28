# 0005: Take the target's callsign from any source and follow it in the sim

- Status: Accepted
- Superseded-by: ADR 0009 (rule 5)
- Date: 2026-12-14
- Amends: ADR 0003 rule 1 (the target moves out of `IPluginLink` into its own port)

## Context

ADR 0002 has the EuroScope plugin send the selected target with its position,
which EuroScope updates only every few seconds, and left following the
matching sim aircraft instead as a separate decision.

The spike has since shown that the sim has the aircraft (spike README):

- With FSLTL injecting VATSIM traffic, each aircraft's ATC ID is its VATSIM
  callsign (finding 13).
- Tracking that sim object every frame is smooth: roll under 0.07°, no
  exceptions (finding 14).
- Estimating from position reports every 5 s, as EuroScope gives them, is
  still to be measured.

So the camera needs only to know which aircraft is selected. That makes a
second place to select it cheap: a browser extension on the web maps
controllers and spotters already use. A spike extension on vatsim-radar.com
(spike `radar-extension`, findings R1–R5):

- It reads the selected callsign from the open pilot panel. The address
  doesn't work, because `?pilot=<CID>` doesn't follow clicks (R1).
- It logs one change per selection, with no repeats (R2, R3).
- Switching from one aircraft to another never passes through "nothing
  selected" (R4).
- It works when loaded unpacked in Brave (R5).

Other sites, such as charts.navigraph.com, should be addable without
changing anything but the extension. None besides vatsim-radar.com has been
tried.

## Decision

### Following the target

1. **The companion follows the sim aircraft whose ATC ID matches the
   callsign.**
   - It compares callsigns with spaces, hyphens and case ignored.
   - It finds the aircraft among aircraft and helicopters within 200 km,
     the SimConnect maximum, and requests its position every visual frame.
2. **A source's own position is only a fallback.** If no sim aircraft
   matches (no traffic injector, out of range, or the pilot not yet
   injected), the companion aims at the source's position when there is one.
   It extrapolates that position as ADR 0002 describes. Otherwise it holds
   the camera where it is, and the tray says the target isn't in the sim.

### Target sources

3. **A target source is a port.** `Spyglass.Core` gets `ITargetSource`: a
   stream of selections, each a callsign or "none", with an optional
   position. `IPluginLink` keeps commands, liveness and the outbound state;
   its inbound `target` becomes the EuroScope source.
4. **The latest selection wins.** When several sources are live, the most
   recent change from any source decides the target. The tray shows the
   target and which source chose it.
5. **A source that goes away selects "none".** That covers the EuroScope
   plugin timing out (ADR 0002 rule 7), and a browser tab closing or leaving
   the site.

### The browser source

6. **One extension with a reader per site.** A Manifest V3 extension holds
   one reader per supported site. A reader is a content script for that
   site's addresses with one job: report the selected callsign, or "none",
   whenever it changes. Adding a site means adding a reader and its host
   permission. Nothing outside the extension knows which site a selection
   came from, except as a label in the tray.
7. **A reader reports when it can't read.** If the page looks like the site
   but the reader can't find what it expects, it reports a "reader broken"
   state. The extension's badge and the tray show it, so a site redesign
   isn't mistaken for "nothing selected". Readers don't fall back to
   guessing.
8. **The extension talks to the companion over a loopback WebSocket.**
   - The background service worker holds one connection to
     `ws://127.0.0.1:52701` (configurable), and content scripts send their
     changes to it.
   - The companion binds `127.0.0.1` only. It accepts a connection only if
     its `Origin` is a configured `chrome-extension://<id>` and its first
     message carries the pairing token shown in the tray, entered once in
     the extension's options.
   - Any web page can open a WebSocket to localhost, so both checks are
     required.
9. **Same contract rules as ADR 0002.**
   - The browser messages (`select`: callsign or "none" plus a site label,
     and `readerState`) are added to the JSON Schema in `protocol/schema/`.
   - The extension's types are generated from it (quicktype, TypeScript),
     never written by hand.
   - The companion parses and validates each message at the boundary and
     drops invalid ones with a logged error id.
   - Every message carries `v`, `type` and `seq`.
10. **The browser only selects.** Camera mode, vantage point and release stay
    with the EuroScope plugin, the tray and the console (ADR 0007). An extension popup could take
    them on later, as a separate decision.

## Open questions

- **Whether a source's position should ever override the sim's**, for
  example when the sim's copy of the aircraft is stale (spike finding 15).

## Alternatives rejected

- **Reading the selection from the address.** vatsim-radar.com only puts the
  pilot in the address when the page is opened that way (R1).
- **Native messaging instead of a WebSocket.** No listening port, but it
  needs a separate host program installed and registered for each browser,
  and that program would still have to relay to the companion.
- **HTTP POST per change.** Simpler than a socket, but it gives no liveness.
  Rule 5 needs to know when the browser has gone, and a later popup would
  need the camera state pushed back.
- **One extension per site.** It would duplicate the connection, pairing and
  options in each one.
- **Site knowledge in the companion**, for example scraping pages or using
  each site's API from C#. It would pull web concerns into the companion,
  and the user's own logged-in browser is what has the selection.
- **Looking pilots up by CID in the VATSIM data feed.** Only needed if the
  address were the source; the panel already shows the callsign.

## Consequences

- **Readers break silently when a site changes its markup**, and rule 7 only
  makes that visible; each reader needs fixing by hand. Each new site's
  terms of use need checking before a reader is published.
- **Without an injector, following degrades.** Following by callsign depends
  on a traffic injector giving sim aircraft their VATSIM callsigns. Without
  one, a browser selection has no position and the camera can't follow it
  (rule 2).
- **The extension needs a build step.** Node is needed for the generated
  TypeScript, which ADR 0002 already requires for regeneration. `check.sh`
  gains the extension's type check and tests.
- **The companion opens a second loopback port**, alongside ADR 0002's UDP
  port.
