# 0023: Follow whichever aircraft is transmitting, from TrackAudio or RDF

- Status: Proposed
- Date: 2026-12-31
- Supplements: ADR 0005 (its target sources), ADR 0013 (its requests)

## Context

Several users asked for the camera to go to the aircraft that is talking.
Neither EuroScope's plugin interface nor the sims say who that is. The voice
client does: EuroScope has no audio of its own, and VATSIM's documentation says
it needs TrackAudio.

TrackAudio serves a WebSocket on port 49080, at `/ws`. It sends `kRxBegin` and
`kRxEnd` with a callsign and a frequency for each transmission on a frequency
the user receives. VectorAudio, which it replaced, sends the same.

## Decision

1. **`voice on` has the camera follow whoever transmits; `voice off`, which it
   starts as, ends that** (jamlen, 31-Dec: an option). It isn't kept between
   runs, as it moves the camera by itself.
2. **The app connects to `ws://127.0.0.1:49080/ws`, only while `voice` is on,**
   and tries again every 5 s. It only listens: it sends nothing but the
   handshake, pongs and a close, so it can't change the user's radio.
   The messages aren't ours, so no schema of ours covers them. `adapters/trackaudio`
   checks the fields it reads and logs a message that lacks them.
3. **Only aircraft count.** A callsign with an underscore is a controller's or an
   ATIS's.
4. **When the camera moves** is `session::Voices`'s decision:
   - to an aircraft when it starts to transmit, not when it ends;
   - at least 4 s after the last move, or the time `voice <seconds>` sets, from 1 to
     60, which also turns it on (jamlen, 31-Dec). That time is kept between runs;
   - never away from an aircraft that is still transmitting;
   - to one still transmitting before one that has finished, then to the latest.
     One that finished over 3 s ago is too late;
   - and nowhere when all are quiet: it stays on the last.

   A transmission whose end isn't heard stops counting after a minute.
5. **Only to aircraft near the camera in the sim:** within `range`, or on
   approach within the 10 NM that the sims list (ADR 0022 rule 7). One flying off
   beyond the range would be dropped again at once.
6. **The user's choice wins.** An aircraft chosen by any other source keeps the
   camera until the user stops following it, or types `voice on` again. Then the
   transmissions that had already begun don't count, so that `none` isn't undone
   by an aircraft still talking.
7. **Each move is said in the console only.** In EuroScope's message tab they would
   bury everything else. TrackAudio's coming and going is said in both.
8. **TrackAudio going away leaves the target,** unlike other sources (ADR 0009): it
   would otherwise swing the camera away from what the user is watching.

9. **Without TrackAudio, the EuroScope plugin overhears what RDF is told**
   (jamlen, 31-Dec). The older Audio for VATSIM client sends the callsigns now
   transmitting, as `WM_COPYDATA`, to a hidden window that the RDF plugin makes in
   EuroScope. Our plugin sees that message through a `WH_CALLWNDPROC` hook on
   EuroScope's thread, changes nothing, and RDF gets it as before.
   - The list goes to the app in `esRequest`'s `transmitting` (ADR 0013), at once when
     it changes. Without RDF it is absent.
   - The app uses it while TrackAudio isn't connected and says so. RDF itself reads
     TrackAudio's WebSocket when that is the client, and its window then gets nothing,
     so no transmission comes twice.
   - The frequency isn't told, and only one of several EuroScopes is told anything.

## Alternatives rejected

- **A separate script that sends `track` as if it were the EuroScope plugin.** It
  works without a change to Spyglass, but it can't know which aircraft are near the
  camera, or that the user chose one, and it is one more thing to start.
- **Making the window RDF makes,** so that RDF isn't needed. The client sends to one
  window only: ours would take the callsigns from an RDF loaded later.
- **Replacing the window's procedure** instead of a hook. RDF and we would have to
  unload in the right order, or EuroScope would crash.
- **Reading RDF itself.** Its tag item isn't readable by other plugins.
- **vPilot and xPilot.** We found no way to read who is transmitting from either.
- **Connecting from the EuroScope plugin.** The app also works without EuroScope, and
  two EuroScopes would report everything twice.

## Consequences

- Someone who only flies, without TrackAudio, can't use it. The Audio for VATSIM client
  needs EuroScope with both plugins loaded.
- A pilot who uses text never moves the camera.
- The X-Plane plugin must be recent enough to list the aircraft near the camera.
