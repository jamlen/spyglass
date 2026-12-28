# 0010: A camera rejection interrupts the camera; only a status change loses it

- Status: Accepted
- Date: 2026-12-14
- Supersedes: ADR 0001 rule 6, its `CAMERA_API` clause

## Context

ADR 0001 rule 6 tracks camera ownership from status messages and
`CAMERA_API` exceptions, and treats either as losing the camera. Rule 7 then
waits for the user to ask for it again.

MSFS spike finding 18 showed that a sim menu rejects every camera update with
`CAMERA_API` while it is open, but sends no status change: the camera stays
acquired, and updates are accepted again when the menu closes. Under rule 6,
opening the pause menu once drops the camera until the user acquires it
again. The rejections also arrive unevenly, so a check on a single frame
flickers.

## Decision

1. **Only a status change loses the camera.** Any status other than
   "acquired" while Spyglass holds or is acquiring the camera is a loss, as
   rule 6 says, with one exception: "not acquired" while acquiring is not.
   The reply to subscribing to the status can arrive before the reply to
   acquiring.
2. **A `CAMERA_API` rejection while holding the camera is an
   interruption.** Spyglass keeps the camera.
   - It sends a pose once a second instead of every frame: the only way to
     find out the sim accepts poses again.
   - It ignores the user's camera input.
   - It ends once 2.5 seconds pass with no rejection, measured from the
     latest one. A rejection only answers a pose, so while a menu is open
     they come one probe apart; a quiet spell no longer than the probe
     interval would end the interruption between every probe and its
     rejection, flipping back to tracking each second.
   - A status change during the interruption is a loss as usual.
3. **A rejection while acquiring is a refusal**, and is a loss: the sim
   turned down the camera before Spyglass ever held it.
4. **Logging is one line when an interruption starts and one when it ends,
   with the count** of rejections, never one line per rejection. A menu
   rejects at the sim's frame rate.
5. **X-Plane taking the camera back,** when the user picks another view, is
   a loss with its own reason, like a camera panel revoke (ADR 0008 rule 5).

## Alternatives rejected

- **Ending an interruption on the status message MSFS sometimes re-sends
  when a menu closes.** It arrived in one spike run and not the other
  (finding 18), so it can't be relied on. If it proves reliable it could end
  an interruption sooner.
- **Stopping poses entirely while interrupted.** Nothing would then show
  that the menu had closed.

## Consequences

- The ownership states are idle, acquiring, tracking, interrupted and lost.
  The tray and console say "the sim isn't accepting the camera" while
  interrupted.
- The app sends the session a tick each frame so an interruption can end.
