# 0001: Drive the MSFS 2024 camera with computed rotation

- Status: Accepted
- Superseded-by: ADR 0008 (rule 5); ADR 0010 (rule 6's `CAMERA_API` clause); ADR 0017 (the spike staying in the repository: its findings are in [`docs/spike-findings.md`](../spike-findings.md))
- Date: 2026-12-13

## Context

The companion app must hold the MSFS 2024 camera at a chosen position and keep
it aimed at the aircraft selected in EuroScope, for spotter, chase and orbit
modes. The only way to do that from outside the sim is the SimConnect Camera
API, which the docs mark as beta. Forum reports raised two risks: repeated
`CameraSet` calls with the WORLD referential leaving the camera looking at the
ground, and targeted aim inheriting the aircraft's roll. The docs also leave out
the numeric values, units and axis order needed to call the API at all.

A spike (`spike/`) answered these on the Windows PC on 2026-12-13, with the
MSFS 2024 SDK current on that date. The runs and their numbers are in the
findings table of [`spike/README.md`](../../spike/README.md). This ADR cites
them as F1–F12.

## Decision

1. **Computed rotation, not targeted aim.** The companion computes the
   camera's heading and pitch towards the target itself and sends them with
   roll 0, using `SIMCONNECT_CAMERA_DATA_MASK_ALL_ROTATION` with the WORLD
   referential for both position and rotation. Targeted aim
   (`ALL_TARGETED`) takes the camera's up vector from the aircraft's attitude
   (F6, F7: camera roll −40° to +42° at 30–45° bank, matched by that model at
   r = 0.999), so it can't hold a level horizon. Computed rotation held roll
   under 0.04° at 23–26° bank and tracked within 0.17° median (F8).
2. **10 Hz update rate.** Repeated sets at 1, 10 and 30 Hz all held their aim
   (F5); 10 Hz tracked a flying aircraft within 1.3° at p95 (F8). Higher rates
   are allowed if a mode needs them; nothing in the spike argues against 30 Hz.
3. **Wire values from the SDK header, not the docs.** WORLD `Position` is
   X = latitude, Y = longitude (degrees), Z = altitude (metres MSL) (F1).
   `Pbh` is sent in the header's Pitch, Bank, Heading order (F3), pitch positive
   down (F4), `Fov` in radians. Referential SIMOBJECT = 1, WORLD = 2;
   `RECV_ID_CAMERA_DATA` = 40, `CAMERA_STATUS` = 41;
   `EXCEPTION_CAMERA_API` = 46; `SIMCONNECT_DATA_CAMERA` is packed to 84 bytes.
4. **Unswap the readback.** `CameraGet` returns heading in `Pbh.Bank` and roll
   in `Pbh.Heading` (F2, F3). The SimConnect adapter swaps them back, in one
   place, so nothing above it sees the quirk.
5. **Native SimConnect through P/Invoke.** The docs never say whether the
   managed wrapper exposes the Camera API; the spike's P/Invoke bindings
   worked unchanged in every run.
6. **Ownership is tracked from status and exceptions, never from return
   codes.** The companion subscribes to camera status before acquiring. It
   sends updates only while `acquiredState` is `ACQUIRED`, and treats any other
   state, or a `CAMERA_API` exception, as having lost the camera: it stops
   sending and reports the loss. Every call returns `S_OK` locally even after
   a revoke; the failure arrives only as messages (F12).
7. **No automatic re-acquire.** After a loss, the companion waits for the user
   to ask for the camera again. A camera panel revoke moves to
   `USER_DISABLED` (F12): the user has said no, and taking the camera back
   would override them.
8. **The companion offers its own release.** While updates flow, the view
   keys only steal the view for 0.1–0.2 s (F11), so the user can't leave the
   add-on camera with them. The tray menu and the EuroScope plugin both get a
   release command, and the companion releases the camera when it exits or
   loses its plugin connection.

## Alternatives rejected

- **Targeted aim (`ALL_TARGETED`).** Simplest to call, but its roll follows
  the aircraft (F7). Rejected outright, not just for spotter mode: chase and
  orbit views have the same level-horizon need.
- **Rolling the targeted camera back in software.** Mixing `TARGETED` and
  `ROTATION` isn't possible: the docs say the targeted mask overrides
  `Pbh`. Computing the rotation ourselves is simpler than compensating for it.
- **Detecting loss by comparing readback with the position sent.** It works
  for a revoke (F12), but a view key press produces the same signal for a
  tick or two (F11), and it needs a `CameraGet` per update. Status messages
  and exceptions are cheaper and unambiguous.

## Consequences

- The companion owns the aiming geometry (heading and pitch from camera to
  target, the spike's `GeoMath`), which is pure and tested on the Mac.
- Chase and orbit modes are expressed as a WORLD camera position computed per
  tick, aimed the same way. The SIMOBJECT referential (positions relative to
  the aircraft) was not evaluated; a later ADR may adopt it for chase mode.
- The minimum supported SDK is the one current on 2026-12-13: older SDKs don't
  have the Camera API at all. The installer or README must say so.
- `ACQUIRED_BY_OTHER` (another add-on taking the camera) is untested. Under
  rule 6 it is treated as a loss like any other.
- `gameControlled` never changed in any run (pause, menu, view key, revoke).
  The companion logs it but doesn't act on it until a case is found.
- The Camera API is beta. These findings hold for the SDK tested; a sim
  update can change them, so the spike stays in the repo to re-run.
