# Spyglass EuroScope plugin

Lets you drive Spyglass from EuroScope (ADR 0013, issue #36). It sends your
requests to the Spyglass app on UDP `127.0.0.1:52703`, shows the app's answers
in its own EuroScope message tab.

- `core/`: what the plugin decides, free of the EuroScope SDK and tested on the Mac.
- `plugin/`: the EuroScope SDK, mouse hook and Winsock adapter around it.

## Use

- **Ctrl+click an aircraft** to follow it. Ctrl+click another to switch to it.
  Ctrl+click the one followed to stop following it.
- `.spyglass click alt` makes it Alt+click instead, and `click shift`
  Shift+click, such as when Ctrl is your push-to-talk key. `click ctrl` goes
  back. It also applies to saved views, and is kept for the next session, in
  `%LOCALAPPDATA%\Spyglass\euroscope.ini`. The rest of this page says Ctrl+click
  for whichever key you set.
- `.spyglass` followed by any console command but `quit`,
  `position import` and `position export`, such as
  `.spyglass track BAW31A` or `.spyglass autozoom spotter`, does what the
  console's command does. `.spyglass help` lists them.
- `.spyglass cinematic off` makes the camera jump straight to a new aircraft,
  aim and zoom together, instead of swinging to it; `cinematic on` goes back.
  `.spyglass cinematic 60` swings at up to 60 degrees a second, twice as fast
  as usual, and zooms faster too. It takes 10 to 120.
  Spyglass remembers both.
- `.spyglass range 10` keeps following an aircraft that flies away until it is
  10 NM from the camera, instead of 5. It takes 1 to 20, and Spyglass
  remembers it.
- `.spyglass ui on` opens Spyglass's own window, and `ui off` closes it.
  Spyglass remembers which, for its next start.
- `.spyglass voice on` moves the camera to whichever aircraft is transmitting,
  on the frequencies you receive in TrackAudio, which must run on the same PC
  (ADR 0023). With the older Audio for VATSIM client instead, load the RDF plugin
  in EuroScope too: Spyglass hears from it who is transmitting. An aircraft you
  choose yourself keeps the camera until you stop following it. `.spyglass voice off` ends it. The camera stays on each
  aircraft for at least 4 seconds; `.spyglass voice 10` makes that 10. It takes
  1 to 60, and Spyglass remembers it.
- In the Spyglass message tab, type the command alone, as `track BAW31A`.
- `.spyglass labels on` shows a label on the aircraft followed, in the sim's
  picture: callsign, airline, route, type, altitude and distance (ADR 0015).
  It is off until then; `.spyglass labels off` hides it.
  `.spyglass labels all` also puts a small tag on every other aircraft in view
  within 3 NM of the camera, or 10 NM in the air, and `.spyglass labels active` leaves out those parked. The labels are dark at
  night in the sim; `.spyglass labels day` or `labels night` fixes the look, and
  `labels auto` goes back. `.spyglass labels radar` shows a controller's label
  instead: wake category, altitude in hundreds of feet with an arrow for a climb
  or descent, type, and distance from the camera. `labels card` goes back, and
  Spyglass remembers which. The route comes from
  the aircraft's flight plan in EuroScope, or else VATSIM's public data. In
  MSFS without the label panel, run the sim windowed or borderless. For airline logos instead of names, put
  `<ICAO>.png` files, such as `THY.png`, in `%LOCALAPPDATA%\Spyglass\logos`;
  [`label/tools/logos`](../label/tools/logos/README.md) makes a set.
- `.spyglass status` says what Spyglass follows. The message tab says when
  Spyglass connects and when it stops answering.

While Spyglass holds the camera, the radar screen shows it in amber: a ring
where it is and a line the way it looks, dotted to the aircraft it follows.
Saved views within 15 km show as small grey-blue squares with their names and
a tick the way each faces. The one the camera is at is green, filled, and
labelled "(camera here)". Ctrl+click a view's square or name to move the
camera there, as `position load` does. Where an aircraft is on the view, the
Ctrl+click follows the aircraft instead.

`.spyglass radar off` hides all of that, and `.spyglass radar on` shows it
again. The setting is kept for the next session, in
`%LOCALAPPDATA%\Spyglass\euroscope.ini`. While it is off, Ctrl+click on an
aircraft and every command still work; `.spyglass position load` moves the
camera to a saved view. Use it rather than taking the radar display out of the
plugin's "Allowed to draw on types", which makes Ctrl+click slower.

A plain click never changes what Spyglass follows. The camera must be held
(`acquire`) to follow anything.

## Build on the Mac

EuroScope is 32-bit, so the plugin has its own build:

```bash
cmake -S spyglass -B spyglass/build/win-x86 -G Ninja -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-windows-x86.cmake -DCMAKE_BUILD_TYPE=Release -DSPYGLASS_TESTS=OFF
cmake --build spyglass/build/win-x86
```

This gives `build/win-x86/euroscope/plugin/Spyglass.dll`. It is not committed.

## Install on the PC

The [installer](../../installer/README.md) does step 1. By hand:

1. Copy `Spyglass.dll` to the PC.
2. In EuroScope, open **Other SET → Plug-ins…**, click **Load**, and choose it.
3. In the same dialog, select it and add the radar display to its "Allowed to
   draw on types". The plugin draws the held camera there, and reads a
   Ctrl+click's aircraft on each radar refresh. Reopen the display if
   Ctrl+click is slow or the camera isn't drawn.
4. If the installer put Spyglass on the PC, the plugin starts it, minimised,
   about 3 seconds after EuroScope loads the plugin, unless it is already
   running. Otherwise run `spyglass.exe` yourself. The Spyglass tab then says
   "connected to Spyglass".

Spyglass's answers and notices go to its own message tab, "Spyglass",
which opens when the plugin loads. It also says when Spyglass connects and
when it stops answering.

The plugin starts Spyglass once each time it loads. If you close Spyglass, it
stays closed until you start it or restart EuroScope. A Spyglass that
EuroScope started closes when EuroScope does, and gives the camera back. One that
you started yourself stays open.

## Two EuroScopes at once

Load the plugin in each EuroScope on the PC, such as one for the air and one
for the ground. Both use the one Spyglass: the latest Ctrl+click or command from
either wins, and both show the camera and what it follows. The camera keeps its
aircraft until the last EuroScope closes. A Spyglass that EuroScope started
stays open until then too. Both write to the same log.

## Logs

`%LOCALAPPDATA%\Spyglass\euroscope.log`. Each Ctrl+click logs `[ESP-CLICK]`
for its press and release, and each change of selection `[ESP-SELECT]`.
A press on a saved view logs `[ESP-VIEW-CLICK]` with the view, or with the
aircraft found under it.
`[ESP-STALL]` says EuroScope held its thread for over 2 s, so the plugin sent
nothing meanwhile; after 5 s Spyglass drops the aircraft EuroScope chose.
