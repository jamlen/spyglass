# Installers

One for each system, each asking which parts to install (ADR 0016). They
install for you alone and need no administrator rights. Run one again to
update, or to add or remove parts. Uninstalling keeps your saved views and log.

The browser extension isn't part of them: Spyglass is ready for it, and
[its own page](../browser/README.md) says how to load it.

## Windows: `Spyglass-<version>-windows-setup.exe`

| Part | Goes in |
|---|---|
| Spyglass, always | `%LOCALAPPDATA%\Programs\Spyglass`, and the Start menu |
| Start with Windows | the Startup folder, minimised |
| EuroScope plugin | `%APPDATA%\EuroScope\PlugIn`, or the folder you choose |
| X-Plane 12 plugin | `Resources\plugins\Spyglass` in the X-Plane folder it finds or you choose |
| MSFS 2024 label panel | `spyglass-label` in MSFS's Community folder, which it finds or you choose |
| Stream Deck plugin and profile | the Stream Deck software, which opens at the end to add them |

The panel shows airlines' names. For logos,
[make a set or use your own](../spyglass/label/tools/logos/README.md) in
`%LOCALAPPDATA%\Spyglass\logos` before installing, and run the installer again
after adding more.

Close Spyglass, EuroScope and your sim first. The installer isn't signed, so
Windows may say it protected your PC: choose **More info**, then **Run anyway**.
Uninstall from Windows' Settings.

To replace or remove the Stream Deck plugin, the installer and uninstaller close
the Stream Deck software and open it again. They leave the profile, as you may
have changed it: delete it in that software. A silent install doesn't open it: double-click `Spyglass.streamDeckPlugin`
in the Spyglass folder. A SOOMFON or Mirabox controller has
[steps of its own](../streamdeck/README.md#soomfon-and-mirabox).

If you copied `Spyglass.dll` by hand to another folder before, unload that
copy in EuroScope's Plug-ins dialog and load the installed one.

It replaces a Spyglass installed by the first installer, made with NSIS, and
keeps its parts and folders.

`/VERYSILENT /SUPPRESSMSGBOXES` installs without asking, with the parts the
installer would have ticked, or those you name, such as
`/COMPONENTS=app,euroscope` (also `startup`, `xplane`, `panel` and `streamdeck`). It exits
with 7, having changed nothing, if a file it must replace is in use.

## Mac: `Spyglass-<version>-mac.pkg`

| Part | Goes in |
|---|---|
| Spyglass, always | `~/Applications/Spyglass.app`, which opens in a Terminal window |
| X-Plane 12 plugin | every X-Plane 12 it finds; if there is none, the folder you choose |

It isn't signed, so macOS blocks it the first time: open **System Settings →
Privacy & Security** and choose **Open Anyway**. To uninstall:

```bash
sh ~/Applications/Spyglass.app/Contents/Resources/uninstall.sh
```

## Linux: `Spyglass-<version>-linux.run`

| Part | Goes in |
|---|---|
| Spyglass, always | `~/.local/lib/spyglass`, the applications menu, and `~/.local/bin/spyglass` |
| X-Plane 12 plugin | the X-Plane folder it finds or you choose |

For 64-bit Intel and AMD, from Ubuntu 20.04 or as new. Run it in a terminal;
`--help` lists the options for running it without questions.

```bash
sh Spyglass-<version>-linux.run
sh ~/.local/lib/spyglass/uninstall.sh # to uninstall
```

## Build on the Mac

A release's installers are built by GitHub Actions ([how](../docs/releasing.md)).
To build them yourself:

```bash
brew install zig
installer/build.sh
```

This builds Spyglass for each system and puts the Mac and Linux installers in
`spyglass/build/`, with `Spyglass-<version>-windows-files.zip`. They are not
committed. It also needs what the Windows
builds do: Homebrew's `llvm` and `lld`, an `xwin` splat (ADR 0003), and the
[SDK files](../README.md#sdk-files).

The Windows installer needs [Inno Setup 7](https://jrsoftware.org/isdl.php),
which only runs on Windows. Unzip the Windows files on a PC that has it, and run
`compile.cmd` there. Where Wine runs, `build.sh` can do that step too: set `ISCC`
to the command for Inno Setup's compiler, such as `wine /path/to/ISCC.exe`.

The panel's `.spb` can only be made by the MSFS SDK on the PC, so the built one
is committed in `spyglass/msfs/panel/built/`. The build stops if the panel's XML
has changed since.
