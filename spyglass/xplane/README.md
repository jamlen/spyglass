# Spyglass X-Plane plugin

Runs the rig inside X-Plane 12 (ADR 0008 rule 5). It takes the intent from the
Spyglass app on UDP `127.0.0.1:52702`, aims the camera every frame, and reports
back what it is doing (ADR 0011).

- `core/`: what the plugin decides, free of XPLM and tested on the Mac.
- `plugin/`: the XPLM and Winsock adapter around it, and the labels' OpenGL drawing.
- `sdk/`: the X-Plane SDK files it builds against.

## Build on the Mac

```bash
cmake -S spyglass -B spyglass/build/win-x64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-windows-x64.cmake -DCMAKE_BUILD_TYPE=Release -DSPYGLASS_TESTS=OFF
cmake --build spyglass/build/win-x64
```

This gives `build/win-x64/xplane/plugin/Spyglass.xpl` and the app,
`build/win-x64/app/spyglass.exe`. Neither is committed.
[`installer/build.sh`](../../installer/README.md) makes the Mac and Linux ones too.

## Install on the PC

The [installer](../../installer/README.md) does this. By hand:

With X-Plane closed. Developer → Reload Plugins doesn't load a changed file
(X-Plane spike finding X5), so every update needs an X-Plane restart.

```powershell
$plugins = "E:\X-Plane\X-Plane 12\Resources\plugins"
Remove-Item -Recurse -Force "$plugins\XpCameraSpike" -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$plugins\Spyglass\win_x64" | Out-Null
Copy-Item <path to>\Spyglass.xpl "$plugins\Spyglass\win_x64\"
```

Then start X-Plane, and run `spyglass.exe` in a terminal. Type `help` for
the commands. `spyglass.exe --help` prints them without starting, and
`spyglass.exe --version` prints the build's version and link protocol.

## Keys

While Spyglass holds the camera, Ctrl with the arrows turns it and Ctrl with
Page Up or Page Down zooms, as in MSFS (ADR 0012). `reset` centres the
aircraft again. X-Plane's own view keys do nothing while the camera is held.

## Labels

The plugin draws the labels in X-Plane's own picture (ADR 0015 rule 15), so a
stream or recording of X-Plane has them, on Windows only. Airline logos come from
`%LOCALAPPDATA%\Spyglass\logos`. The plugin must be as new as the app: with an
older one they are in windows of Spyglass's own over X-Plane, which a stream of
X-Plane leaves out. A pilot client such as xPilot may draw tags of its
own too: they can be on at the same time.

## Logs

- The plugin writes to X-Plane's `Log.txt`, each line starting `[Spyglass]`.
- The app writes to `spyglass.log` in its data folder: `%LOCALAPPDATA%\Spyglass`
  on Windows, `~/Library/Application Support/Spyglass` on a Mac and
  `~/.local/share/spyglass` on Linux.

## Saved views

Save the camera's view under a name at an airport, and go back to it later
(issue #44):

- `position save EGCC tower` saves the view on screen, in X-Plane or MSFS:
  position, heading, pitch and zoom. Saving under a name used before
  replaces it.
- `position load EGCC tower` moves the camera there; `acquire EGCC tower`
  takes the camera and moves it there.
- `position list EGCC` lists the airport's views and marks the default:
  the one `position default EGCC tower` marked, otherwise the first saved.
- `position rename EGCC tower cab` names it `cab` instead.
- `position delete EGCC tower` removes it.

The ICAO can be left out once there is an airport in context: the last one
named, otherwise the only airport with saved views within 8 km of the
camera. `status` shows which. `acquire` alone takes the camera where it is. `pos`
is short for `position`, as in `pos load EGCC tower`.

The views are kept in `positions.json` in the same folder as the log. If that
file can't be read, Spyglass says so and doesn't write over it. The
`views.json` beside it, from earlier versions, is no longer read and can be
deleted.
