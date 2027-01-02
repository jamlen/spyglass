# 0025: Turn ChasePlane off while Spyglass has MSFS's camera

- Status: Proposed
- Date: 2026-12-31
- Supplements: ADR 0001 (rules 6 to 8: who has the camera)

## Context

Several users reported that Spyglass doesn't work alongside ChasePlane, Parallel 42's
camera add-on for MSFS. We have no log of it failing, so **the exact cause isn't known**.
What is known, all from others' work:

- ChasePlane holds the same add-on camera through the same Camera API, all the
  time it is on: MSFS reports the camera as `ACQUIRED_BY_OTHER`, and as
  `NOT_ACQUIRED` once ChasePlane is turned off
  ([p06, p09](https://github.com/dual-input/dualinput/tree/main/experiments), ChasePlane 2026.39.1.16).
- Asobo describes the camera as a queue: the last to ask has it, and it goes back to
  the one before on release. In those runs another program did take the camera from
  ChasePlane, in the cockpit, for about 4 s. So holding it isn't enough to explain
  the reports.
- With ChasePlane turned off first, that program took and moved the camera as usual.
- Parallel 42 says that add-ons which need the sim's own camera need ChasePlane
  [turned off](https://parallel42.com/blogs/wiki/chaseplane-why-a-complete-replacement).

ChasePlane's bridge serves a WebSocket on port 8652, which its own remote control page,
Pop Out Panel Manager and Stream Deck plugins use. It has a command,
`set_master_enabled`, that turns ChasePlane off and on. Parallel 42 doesn't document
it, so an update can change it.

## Decision

1. **Spyglass turns ChasePlane off before it asks MSFS for the camera, and on again
   once it lets go,** loses the camera, or closes. It says both, in the console and window.
2. **The app stays connected to `ws://127.0.0.1:8652/` while MSFS is the sim in use,** and
   tries again every 5 s. Finding out only on `acquire` would make everyone without
   ChasePlane wait: Windows takes about 2 s to report that nothing listens.
3. **An acquire waits until ChasePlane says it is off, and at least 1.5 s after asking.**
   That is what the runs above waited; nobody has tried less. It never waits over 3 s:
   then Spyglass takes the camera anyway and says what went wrong.
4. **The user's choice wins.** A ChasePlane that was off stays off. One the user turns on
   again while Spyglass has the camera isn't turned off a second time, as in ADR 0001 rule 7.
5. **There is no setting.** Without ChasePlane nothing changes.

## Alternatives rejected

- **Moving ChasePlane's camera instead of MSFS's.** It can place its camera and follow
  traffic, as ComSpotter has it do. But Spyglass's zoom, framing, saved views and labels
  all rest on placing the camera itself every frame.
- **Only telling users to turn ChasePlane off.** They would have to do it each time,
  and turn it on again.
- **Taking the camera back whenever ChasePlane takes it.** Two programs would fight over
  it, and ADR 0001 rule 7 rules it out.

## Consequences

- If Spyglass is killed while it has the camera, ChasePlane stays off until the user
  turns it on.
- Not yet tried with ChasePlane. If it doesn't help, the log of a failed run comes first.
