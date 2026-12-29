# 0011: The X-Plane intent link sends snapshots, with an acquire id

- Status: Proposed
- Date: 2026-12-15
- Supplements: ADR 0002 rule 6 and ADR 0008 rules 5 and 6

## Context

ADR 0008 puts the rig inside the X-Plane plugin and has the app send it the
camera intent over loopback UDP (`127.0.0.1:52702`), under ADR 0002's
contract rules. It leaves the messages themselves open.

ADR 0002 rule 6 makes state a snapshot and acknowledges commands: a command
is resent until a state message reports its `seq` applied. Camera ownership
needs care on this link: X-Plane takes the camera back when the user picks
another view, and ADR 0001 rule 7 says Spyglass must then wait for the user
to ask again. A "hold the camera" flag that is resent could take the camera
straight back after such a loss.

## Decision

1. **Two messages, both snapshots.** The app sends `intent`; the plugin
   sends `xplaneState`. Each carries `v`, `type` and `seq` (ADR 0002 rule
   5) and replaces the previous one, so a lost datagram is repaired by the
   next. There are no commands to acknowledge.
2. **`intent` is everything the plugin needs:** whether to hold the camera,
   an `acquireId`, the view (position, heading, pitch, zoom) when the app
   has one, the target callsign, if any, and how much of the view's width
   the target's wingspan fills as the zoom follows its distance
   (`autoZoom`, null for off, issue #33), and how far off centre to put
   the target (`nudge`, ADR 0012). `cutToTarget` says to cut to a new
   target instead of gliding to it (`cinematic off`); it is optional, and
   absent means glide. `panDegPerSecond` is the fastest it glides there
   (`cinematic <deg/s>`), 30 when absent. The app sends it when it
   changes and at least once a second.
3. **The acquire id stops a resent intent re-taking the camera.** The app
   raises `acquireId` each time the user asks for the camera. The plugin
   takes the camera only for an id it hasn't served. If it loses the camera
   to a view change, it reports that for that id and doesn't take it again
   until a higher id arrives.
4. **Holding without a view holds X-Plane's current view**, as ADR 0007
   rule 4 says. The plugin reports where its camera is in every
   `xplaneState`, held or not, and the app adopts that as its view. When
   the camera is released or lost, the app drops its view, so the next
   acquire starts from wherever the user has since left X-Plane's camera,
   not from where Spyglass last had it. A position typed before that
   acquire still wins.
5. **`xplaneState` reports what the plugin is doing:** the camera `free`,
   `held` or `lost` for an `acquireId`; where the camera is; the target's
   state (tracking, not found, bad position) and range; and `appliedSeq`,
   the last intent it applied. It is sent ten times a second (20 while it
   also carries the other aircraft near the camera, ADR 0015 rule 8) and straight
   after each intent, to the address the intent came from (ADR 0002 rule 1).
6. **A console command is shown as done when `appliedSeq` reaches its
   intent** and the state says what happened, as issue #19 requires.
7. **Liveness, both ways, at 3 s.** The app treats the plugin as gone, and
   the sim as disconnected (ownership's `SimDisconnected`), after 3 s
   without `xplaneState`. The plugin releases the camera after 3 s without
   `intent`, so a crashed app can't leave the user stuck in the camera.

## Alternatives rejected

- **Acknowledged `acquire` and `release` commands, per ADR 0002 rule 6.**
  This needs a resend timer, a give-up rule and duplicate detection on both
  sides. The acquire id gets the same safety with a snapshot.
- **The plugin deciding ownership itself.** The ownership rules live in the
  session (ADR 0008 rule 3), so MSFS and X-Plane follow one set.

## Consequences

- Each app run starts its `acquireId`s from the clock (milliseconds since
  the epoch), so a restarted app's ids are new to the plugin however soon
  it restarts. Guessing a new app from 3 s of silence failed both ways: an
  app back within 3 s had its first acquire ignored, and an X-Plane freeze
  of over 3 s made the plugin forget the id it was holding for.
- A new `acquireId` that arrives while the plugin holds the camera is
  taken as held for that id: the release before it was never seen.
- `autoZoom` is required, so it is protocol version 2 rather than an
  optional field in version 1 (ADR 0002 rule 5): a version 1 plugin would
  confirm an intent asking for auto-zoom and then ignore it. The plugin and
  the app are updated together.
- The link is loopback only, so datagrams are taken not to arrive out of
  order. A receiver applies the latest one it gets.
