# Spyglass for MSFS

`spyglass.exe` drives MSFS 2024's camera itself, over SimConnect's protocol
(ADR 0008 rule 4, ADR 0018). There is no MSFS add-on to install, unless you want the label in
MSFS's own picture (below).

- `core/` decides everything: when to take and release the camera, which
  pose to send each frame, and how to find the target by its `ATC ID`. It
  is portable and tested on the host.
- `simconnect/` is the Windows adapter: it passes MSFS's messages to the
  core and makes the calls the core asks for.
- `client/` is the connection it makes them over, `spyglass-msfs.dll`. It is
  under the [LGPL](client/README.md), unlike the rest.
- `panel/` is the label panel, an MSFS add-on.

## Running

Start MSFS, then run `spyglass.exe` (with `spyglass-msfs.dll` beside it) in a
terminal. It connects when MSFS answers, and retries every 2 s until then.
If the X-Plane plugin answers, Spyglass uses X-Plane instead, until the
plugin goes quiet.

The sound can be wrong or missing while Spyglass holds the camera: see
[Known problems](../../README.md#known-problems).

## The label in MSFS's picture

Without the panel, `labels on` draws the label in a window over MSFS, which a
stream of MSFS alone leaves out (ADR 0015). To have it in the picture, on the
PC, tick **MSFS 2024 label panel** in the [installer](../../installer/README.md),
or build it there with the MSFS 2024 SDK installed:

1. Put any airline logos in `%LOCALAPPDATA%\Spyglass\logos`. For logos added
   later, install the panel again.
2. Close MSFS and run `panel\install.cmd`. If the SDK isn't in
   `C:\MSFS 2024 SDK`, add `-Sdk "<its folder>"`.
3. Start MSFS and load a flight. The panel opens by itself when the labels are
   on and Spyglass holds the camera. If it doesn't, open "Spyglass label" from
   the toolbar. It covers the whole picture, but shows only the labels.

Install it again when it changes.

`panel\install.cmd -Remove` takes it out. Spyglass's console says where the
label is drawn.

## What it relies on

These all come from the camera spike's runs (ADR 0001):

- **The camera is aimed by Spyglass.** It sends the heading and pitch it
  works out, with roll 0, so the horizon stays level.
- **A pose is sent on each of MSFS's frames.** The frames are counted from
  the user aircraft's data, which MSFS sends once per frame.
- **A sim menu refuses camera updates without taking the camera.** While
  updates are refused, Spyglass sends one a second, until 2.5 s pass
  without a refusal (ADR 0010).
- **The target is the aircraft whose `ATC ID` is its callsign.** FSLTL
  puts the VATSIM callsign there.

## Logs

The app's log, `%LOCALAPPDATA%\Spyglass\spyglass.log`, has its MSFS lines
starting `[MSFS-`.
