# 0012: The sims report look and zoom key presses as counts; the app applies them

- Status: Proposed
- Date: 2026-12-15
- Supplements: ADR 0011 rules 1 and 2

## Context

While Spyglass holds a sim's camera, the sim's own look and zoom keys don't
move it: the camera is set every frame from the app's view (issue #31). The
user wants those keys to adjust what Spyglass shows: turn or zoom the held
view, and, while following an aircraft, nudge the framing or make the
aircraft fill more or less of the view.

Key presses happen in the sim, but the view, the target and auto-zoom live
in the app (ADR 0008 rule 3). Two sims must behave the same. The X-Plane
link is loopback UDP, where a datagram can be lost (ADR 0011 rule 1).

## Decision

1. **The sims count presses; they don't act on them.** Each sim keeps a
   running count of presses of six keys: look left, right, up and down, and
   zoom in and out. Its report carries the counts (`keys`). Counts only
   rise; a lost report loses no press, because the next one still has it.
2. **The app applies the difference.** It compares each count with the
   last it saw and applies the presses in between. A count lower than the
   last (the plugin or MSFS restarted) is a new baseline, with no presses.
3. **A held key repeats.** The first press counts at once; while the key
   stays down, another counts every 150 ms. A held key repeats faster than
   that (X-Plane fired a held command every frame, spike finding X6).
4. **Keys are taken only while the camera is held.** Otherwise the sim's
   keys do what they normally do.
5. **What a press does depends on the camera:**

   | | Look keys | Zoom keys |
   |---|---|---|
   | No target | turn the held view | zoom the held view |
   | Following, auto-zoom wide, on or spotter | nudge the framing | turn auto-zoom off, then zoom the held view from the zoom shown |
   | Following, auto-zoom off | nudge the framing | zoom the held view |

   The nudge is measured in shares of the view's width, 2% a press, up to
   half the width (the aircraft's centre on the view's edge), so the
   aircraft keeps its place on screen whatever its distance and zoom.
   Shares of its wingspan were tried first: that is a fixed distance at the
   aircraft, which grows on screen as it comes closer whenever auto-zoom is
   off or at its limit, and an aircraft framed on approach left the view
   after landing (17-Dec). It carries over to the next target; `reset`
   clears it. The intent carries the nudge (`nudge`) alongside the share
   (`autoZoom`), so the rig in either sim applies it.

   A zoom key under auto-zoom takes the zoom over, as an operator takes the
   zoom rocker: the held view's zoom becomes the one the sim last showed the
   target at (the target report's `zoom`), zoomed by the press, and
   `autozoom` gives it back. Changing auto-zoom's share instead was
   rejected: auto-zoom's limit (zoom 32) holds a far aircraft at the limit
   whatever the share, so a press could do nothing at all.
6. **Which keys.** The same in both sims: Ctrl with the arrows looks, and
   Ctrl with Page Up or Page Down zooms. MSFS takes them through SimConnect
   input events; X-Plane through a key sniffer, after its own windows, so a
   key typed into one is left alone. X-Plane's own look and zoom commands
   are no longer taken: following them first kept the user's bindings, but
   gave the two sims different keys (decided 17-Dec).

## Consequences

- One set of rules, in the app, for both sims, tested on the host.
- `keys` and `nudge` are required, still in protocol version 2, which no
  release has used yet.
- The app saves a view turned or zoomed by the keys, like any other.
- Presses are applied once the report arrives: at once in MSFS, which
  reports on a press, and within X-Plane's 100 ms report interval.
- MSFS's keys work, tried on the PC (16-Dec). X-Plane's key sniffer is
  not yet tried there.
