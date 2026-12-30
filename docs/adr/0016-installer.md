# 0016: A native installer for each of Windows, Mac and Linux, that asks which parts to install

- Status: Proposed
- Date: 2026-12-26
- Supplements: ADR 0008 rule 12, whose Mac and Linux builds start here

## Context

Spyglass is an app, a EuroScope plugin and an X-Plane plugin, each copied by
hand to a different folder. All three must come from the same build, as an old
plugin can't talk to a new app. Issue #23 asks for an installer that puts each
part where it belongs and asks which ones to install.

Everything is built on the Mac (ADR 0008 rule 12) and checked there
(ADR 0004). Until now Spyglass only built for Windows, as the app and the
X-Plane plugin used Winsock and Win32. EuroScope and MSFS only run there, but
X-Plane 12 also runs on Mac and Linux.

## Decision

1. **Each system gets its own native installer**, with nothing run under
   Wine: a setup program for Windows, a `.pkg` for the Mac, and a
   self-extracting script for Linux.
2. **The app and the X-Plane plugin build natively for all three.** They
   share loopback UDP and TCP adapters over Winsock or BSD sockets, so the
   browser extension's link (ADR 0014) works on all three too. Off Windows
   the MSFS side is an empty class that never connects, and Spyglass waits
   for X-Plane. The label (ADR 0015) is drawn with Win32, so `labels on` is
   refused there for now.
3. **Every installer asks which parts to install.** The app is always
   installed.

   | Part | Windows | Mac | Linux |
   |---|---|---|---|
   | App | yes | yes | yes |
   | X-Plane 12 plugin | choice | choice | choice |
   | EuroScope plugin | choice | | |
   | MSFS 2024 label panel | choice | | |
   | Stream Deck plugin (ADR 0022) | choice | | |
   | Start with Windows | choice | | |

4. **All are built on the Mac** by `installer/build.sh`, and
   `scripts/check.sh` checks that they build, except for the Windows one's
   last step. Apple's `pkgbuild` and `productbuild` make the Mac one, and
   `tar` the Linux one. Inno Setup makes the Windows one, and only runs on
   Windows or under Wine. So the Mac builds every file that goes in it and
   zips them with the script, and Inno Setup compiles that zip's folder on a
   PC, or wherever Wine runs. A release's are built the same way on GitHub's
   Mac and Windows runners (ADR 0019). The Linux binaries are cross-compiled with Zig, for glibc 2.31 and
   newer with libc++ inside. The Mac ones run on Apple silicon and Intel,
   from macOS 12.
5. **They install for one user and need no administrator rights.** The app
   goes in `%LOCALAPPDATA%\Programs\Spyglass`, `~/Applications` or
   `~/.local/lib/spyglass`, apart from the saved views and log.
6. **Running one again updates or changes the install.** It records where it
   put each plugin. A part left out this time, or moved, is removed from
   where it was, so no old plugin is left behind.
7. **On Windows it changes nothing while a file it must replace is in use.**
   It names the program to close and offers to retry. Mac and Linux let a
   running program keep its old file, so there the new one is swapped in.
8. **X-Plane is found** from `x-plane_install_12.txt`, which X-Plane's
   installer writes, and in Steam's own library. Windows and Linux let the
   user choose another folder. The Mac's installer has no page for that, so
   it installs in every X-Plane 12 it finds, and asks only if it finds none.
9. **The MSFS label panel is packed from its sources and one built file.**
   Only the MSFS SDK on the PC can make its `.spb`, so that file is committed
   in `spyglass/msfs/panel/built/`, and `build.sh` stops if the XML it is made
   from has changed since. The installer finds the Community folder in MSFS's
   `UserCfg.opt`, and won't change the panel while MSFS runs. Airline logos
   aren't shipped (ADR 0015 rule 6): the user's own are copied in from
   `%LOCALAPPDATA%\Spyglass\logos`.
10. **EuroScope's settings are left alone.** The last page says how to load
   the plugin, as doing it automatically means editing EuroScope's own files.
11. **Uninstalling keeps the saved views and logs.**
12. **The Windows installer replaces one made with NSIS**, which test builds
   of 0.2.0 used. It runs that one's uninstaller, then installs the same parts
   in the same folders.
13. **Stream Deck's own software adds its plugin.** The Windows installer opens
   the plugin's file when the user chooses Finish. Copying the plugin into Stream
   Deck's folder may skip its profiles. To replace or remove the plugin, it asks
   Stream Deck to quit (`StreamDeck.exe --quit`) and deletes the plugin's
   folder, as PilotsDeck's installer does. It leaves the profile, which the user
   may have changed.

## Alternatives rejected

- **NSIS for Windows.** It builds on the Mac, and was used at first. But 3 of
  VirusTotal's 70 scanners flagged the installer, one of them naming NSIS, and
  flightsim.to, where Spyglass is to be shared, counts such detections.
- **An MSI for Windows.** A trial one had no detections, where a trial Inno
  Setup one had 3. But finding the sims, checking for files in use and adding
  the user's logos would each need code of our own inside it. It is the
  fallback if flightsim.to rejects the Inno Setup one.
- **A `.deb` or `.rpm`.** Each covers some distributions, installs for all
  users as root, and has no good way to ask for a folder in the user's home.
- **A Flatpak or AppImage.** Neither can put a plugin in X-Plane's folder as
  part of installing.
- **An installer for each sim.** The app is the same for both, and one PC can
  have both.
- **Building the Linux version in Docker.** It works, but needs Docker
  running for every check; Zig is one Homebrew package.

## Consequences

- The Mac needs `brew install zig`, or `check.sh` fails.
- `check.sh` doesn't catch a mistake in the Windows installer's script: that
  shows when Inno Setup compiles it.
- `check.sh` takes longer: it builds Spyglass for two more systems.
- Nothing is signed by a known developer, so Windows SmartScreen and macOS
  Gatekeeper warn about it. Signing needs a paid certificate for each.
- An X-Plane folder that only an administrator can write to can't be
  installed into.
- Anything new in the app that uses Win32 needs a version for the others, or
  an empty one as MSFS and the label have.
- The browser extension (#42) isn't a part yet, as an installer can't add it
  to Chrome. The app it needs is installed, and the installers are to open its
  Chrome Web Store page once it has one.
