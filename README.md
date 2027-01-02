# Spyglass

Select an aircraft in EuroScope, and Spyglass, a companion app, points the Microsoft
Flight Simulator 2024 camera at it. The EuroScope plugin draws the camera's
position and view on the radar screen.

EuroScope and MSFS run on Windows. With X-Plane 12, Spyglass also runs on Mac and
Linux. Development happens on a Mac.

## Install

Download the installer for your system from the
[latest release](https://github.com/jamlen/spyglass/releases/latest).
[What each part does, and the warning you will see](installer/README.md),
because the installers aren't signed.

## Labels and airline logos

`labels on`, in Spyglass's window, labels the aircraft it follows in the sim's
picture. [More label commands](spyglass/euroscope/README.md) show other aircraft
or a controller's label. Labels are on Windows only, and show airlines' names.
Logos don't come with Spyglass, as they are trademarks, but
[you can add them yourself](spyglass/label/tools/logos/README.md).

## Known problems

- **MSFS 2024: the sound can be wrong or missing while Spyglass holds the
  camera, depending on the aircraft.** `release` gives the camera back. It looks
  like a bug in MSFS's Camera API,
  [reported on the MSFS developer forum](https://devsupport.flightsimulator.com/t/camera-api-cockpit-sound-used-when-custom-camera-is-acquired-interior-audio-regardless-of-reference/17578).
  In October 2026 Asobo said it won't be fixed in Sim Update 7. We haven't found
  a way round it: when Spyglass changes the camera state, MSFS undoes it at once.

## What's here

| Folder | What |
|---|---|
| [`spyglass/`](spyglass) | Spyglass, being rewritten in C++ ([ADR 0008](docs/adr/0008-cpp-core-and-rig.md)): `rig/` is the per-frame core, `session/` decides what it follows, `sim/` is the report both sims give it, `adapters/` holds the intent link, the console parser, the saved view, VATSIM's flight plans, TrackAudio's transmissions ([ADR 0023](docs/adr/0023-follow-voice.md)) and ChasePlane's switch ([ADR 0025](docs/adr/0025-chaseplane.md)), `label/` and `overlay/` are the label on the followed aircraft ([ADR 0015](docs/adr/0015-label-overlay.md)), `app/` is the executable, [`msfs/`](spyglass/msfs/README.md) its MSFS side, [`xplane/`](spyglass/xplane/README.md) the X-Plane plugin, and [`euroscope/`](spyglass/euroscope/README.md) the EuroScope plugin. The C# `Spyglass.Core` stays until it is deleted. |
| [`browser/`](browser/README.md) | The Chrome extension: follow the aircraft selected on vatsim-radar.com, or on another website you add ([ADR 0014](docs/adr/0014-browser-link.md)) |
| [`streamdeck/`](streamdeck/README.md) | The Stream Deck plugin, with its profiles, and the same plugin for SOOMFON's and Mirabox's controllers ([ADR 0022](docs/adr/0022-stream-deck.md)) |
| [`protocol/`](protocol) | The JSON Schema for the app ↔ plugin, app ↔ browser and app ↔ Stream Deck messages and the generator for their C++ and TypeScript types ([ADR 0002](docs/adr/0002-plugin-companion-link.md), [ADR 0011](docs/adr/0011-xplane-intent-link.md), [ADR 0013](docs/adr/0013-euroscope-request-link.md)) |
| [`ui/`](ui/README.md) | The page in Spyglass's window, which `ui on` opens, and which phones and tablets get with `phone on` |
| [`spyglass/xplane/sdk/`](spyglass/xplane/sdk/README.md) | The X-Plane plugin SDK files the Spyglass plugin builds against |
| [`site/`](site/README.md) | The website, [simspyglass.app](https://simspyglass.app), with the help |
| [`installer/`](installer/README.md) | The installers for Windows, Mac and Linux, which ask which parts to install ([ADR 0016](docs/adr/0016-installer.md)) |
| [`icon/`](icon/README.md) | The app's icon, and the script that makes its Windows and Mac files |
| [`cmake/`](cmake) | The toolchains for cross-compiling from the Mac: clang-cl for Windows, Zig for Linux |
| [`scripts/`](scripts) | Local checks ([ADR 0004](docs/adr/0004-local-checks.md)) |
| [`docs/adr/`](docs/adr/README.md) | Architecture decision records |
| [`docs/spike-findings.md`](docs/spike-findings.md) | What early experiments showed about MSFS, EuroScope, X-Plane and VATSIM Radar, which the decision records cite |

## SDK files

The Windows builds need files that aren't ours to share (ADR 0017). Copy them
once from a PC that has them, or set the variable to the folder they are in:

| Files | From | To | Variable |
|---|---|---|---|
| `EuroScopePlugIn.h`, `EuroScopePlugInDll.lib` | EuroScope's `PlugIn` folder, `%APPDATA%\EuroScope\PlugIn` | `~/.euroscope-sdk` | `EUROSCOPE_SDK_DIR` |

The first Windows build also downloads Microsoft's WebView2 SDK, 10 MB, into
`~/.webview2-sdk`, or the folder in `WEBVIEW2_SDK_DIR`.

The Mac and Linux builds, and the tests, don't need them.

## Checking changes

Every pull request is checked locally ([ADR 0004](docs/adr/0004-local-checks.md)).
GitHub Actions only publishes: [how to make a release](docs/releasing.md).

Once per clone, install the pre-push hook:

```bash
scripts/install-hooks.sh
```

After that, every `git push` runs `scripts/check.sh` on the commits being
pushed and refuses the push if it fails. Once GitHub has the commit, a passing
check is recorded as a `local-check` commit status. To run the check yourself:

```bash
scripts/check.sh
```

It needs the .NET 10 or later SDK, Node 20.12 or later, ShellCheck and Zig
(`brew install zig`), and the GitHub CLI signed in.

The Windows parts of the check need the [SDK files](#sdk-files).

## Contributing and security

[CONTRIBUTING.md](CONTRIBUTING.md) says how to help, and
[SECURITY.md](SECURITY.md) how to report a security problem privately.

## Licence

[MIT](LICENSE), except the connection to MSFS, `spyglass/msfs/client/`, which is
under the [LGPL-3.0](spyglass/msfs/client/README.md). The libraries in
`spyglass/third_party/` and the X-Plane SDK in `spyglass/xplane/sdk/` have their
own licences, beside them. EuroScope,
Microsoft Flight Simulator, X-Plane and VATSIM belong to their owners, who
aren't involved with Spyglass.
