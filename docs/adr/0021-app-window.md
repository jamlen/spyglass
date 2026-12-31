# 0021: Spyglass's window is a web page inside the app, and the terminal stays behind a switch

- Status: Proposed
- Date: 2026-12-29
- Supersedes: ADR 0007 rule 1's tray as the next front end, and its
  consequence that Spyglass is a console executable
- Supplements: ADR 0014, ADR 0016

## Context

The user wants a window in place of the terminal, and has settled its design
on a clickable mock-up: the website's look, a north-up map that can be hidden,
the aircraft nearby, the saved views at the airport, a log of what happened, and
the settings in one line, or as pop-up menus in a narrow window. It has no
command line. The map has four ranges, which the user can change. They also
asked whether it could be an iPad or Android app.

What it has to fit:

- Spyglass is one C++ program, built on a Mac for Windows (clang-cl), Mac and
  Linux (Zig, glibc 2.31). Its Windows installer is a few megabytes.
- One loop, every 2 ms, answers each of MSFS's frames with a camera pose.
  Nothing may hold it up.
- It runs beside a flight simulator, which needs the memory and the graphics
  card more than Spyglass does.
- The EuroScope plugin starts it minimised, without taking the focus.
- The mock-up, the website and the browser extension are already HTML, CSS and
  TypeScript.

What each system offers for showing a web page in a program's own window:

- **Windows:** WebView2, Edge's engine. It is
  [part of Windows 11, and on most Windows 10 PCs](https://learn.microsoft.com/en-gb/microsoft-edge/webview2/concepts/distribution).
  Its loader can be linked in, so there is no DLL to ship, and has a BSD
  licence.
- **Mac:** WKWebView, part of macOS.
- **Linux:** WebKitGTK, which
  [comes in three incompatible versions](https://github.com/webview/webview)
  depending on the distribution.

## Decision

1. **The window is a web page, `ui/`, built into the program.** It is
   TypeScript with no framework, type checked and tested by `scripts/check.sh`
   like `browser/`. Its fonts are built in too. It loads nothing from the
   internet.
2. **Windows shows it in WebView2 and the Mac in WKWebView**, in an ordinary
   window. Each host is a small file of ours: open the window, pass messages,
   remember its place and size. The page and the app talk through the web view
   itself, so no port is opened.
   - Two of the page's words are for the host, not the app: `small` for a strip
     with only what the camera is on, to sit beside EuroScope, and `large` for
     the size it had.
3. **On Linux it opens in the user's browser**, served by Spyglass on loopback.
   The address holds a secret made at each start, and Spyglass checks it and
   the `Host` and `Origin` headers, so other pages can't use it. The terminal
   Spyglass runs in stays open, as today, and closing that stops it.
4. **The page shows snapshots and sends requests**, as the extension's menu does
   (ADR 0014 rule 11). `uiState` carries everything the window shows, on a
   change and at most ten times a second. `uiRequest` carries one choice, which
   does what the same typed command does. Both are in `protocol/schema/`. The
   page keeps no copy of a setting. An answer names the request it is for, so
   the window can show it beside what it is about. The log is the lines the
   terminal would have shown, with their times.
5. **The page doesn't know what is showing it.** It never uses a file path or
   anything only one host has: a zip to import is sent as its contents, and an
   export comes back the same way. That is what lets a tablet or phone show
   the same page later (rule 10).
6. **The window has the main thread, and the loop gets one of its own.** macOS
   allows windows only on the main thread. They share two queues, as the
   console's reader thread does now, so a slow page can't delay a pose.
7. **It costs little when it isn't looked at.** While the window is minimised,
   Spyglass sends it nothing, suspends WebView2, and asks the sim for the other
   aircraft only if the labels need them. While it shows, Spyglass asks for them
   even with labels off, for the list and the map.
8. **The map has four ranges, which the user can change.** They start as 1, 3,
   5 and 10 NM, and each can be from 0.5 to 40 NM. Spyglass remembers them, and
   the one picked.
   - The map draws rings at half the range, the range, and one and a half times
     it, so every range looks alike.
   - It shows the aircraft the sim reports, out to its edge. The labels need
     them only to 10 NM, so the map asks for more. MSFS finds aircraft up to
     40 km (21.6 NM) from the user's own, so the map may be empty beyond that.
   - They come about once a second. X-Plane's plugin sends them in a message of
     their own, `xplaneNearby`, as its state has no room for them.
   - The camera's beam shows where it looks now, whatever it follows, and is as
     wide as its picture, so it narrows as the camera zooms in.
   - The followed aircraft waits at the map's edge when it is further out.
   - It leaves out parked aircraft, which at a big airport hide the rest: those
     that haven't moved for five minutes, as with `labels active`. The list has
     them in one row that opens, and the followed one always shows. From 8 NM up, aircraft on the
     ground are dots, as the whole airport is no larger than the camera's mark.
   - A callsign goes on whichever side of its aircraft is free, and is left out
     where none is. The followed one comes first, then those in the air.
   - How far away Spyglass follows an aircraft is a setting of its own, the
     same as the `range` command.
9. **The terminal stays, as `spyglass --console`**, with every command.
   - Until the window is the default, `ui on` opens it beside the terminal and
     `ui off` closes it, from the terminal or EuroScope, while Spyglass runs on.
     Spyglass remembers which, and starts the same way. It is off to start with.
   - It is for testing, for a fault report, and for a PC where the window can't
     open. If WebView2 is missing, Spyglass says so and opens the terminal.
   - The Windows installer looks for WebView2 and, if it is missing, offers to
     get it from Microsoft.
   - Closing the window stops Spyglass, as closing the terminal does. Commands
     typed in EuroScope work as before.
   - `spyglass.exe` becomes a windowed program, which opens a console only for
     `--console`. EuroScope's way of starting it still works.
10. **Tablets and phones come after, as a second screen for the Spyglass on the
    PC**, and have an ADR of their own, ADR 0024. They would open the same page in their
    browser, over the home network. A phone gets a layout of its own: the
    aircraft followed on top, with tabs below for the map, the aircraft, the
    views and the settings. Importing and exporting stay on the PC. Listening on
    the network would be off until switched on, and each device paired with a
    code, since whoever reaches the page can move the camera. Nothing in the
    first version listens beyond the PC.
11. **The window is light or dark as the user chooses**, with an icon at its top:
    Light, Dark or System, which is how the computer is set and the default.
    Spyglass remembers it, and the window's frame matches. It is apart from
    `labels day` and `labels night`, which are about the picture in the sim.

## Alternatives rejected

- **Dear ImGui.** Small, MIT, and builds everywhere we do. But it draws its own
  controls, so the approved design would have to be redrawn by hand, and a
  tablet couldn't show it.
- **Qt.** Complete and mature, but its libraries are far larger than Spyglass,
  its [LGPL terms](https://www.qt.io/development/open-source-lgpl-obligations)
  sit badly with our single static program, and it has to be built for three
  systems from a Mac.
- **Slint.** Small, and [free for desktop apps](https://github.com/slint-ui/slint/blob/HEAD/LICENSE.md)
  that credit it. It adds Rust to three cross-builds and another language for
  the design, and shares nothing with the website or the extension.
- **A native window for each system.** Three windows to write and keep alike.
- **Electron or Tauri.** Electron ships a whole browser with each copy. Tauri
  uses the same web views as this decision, but wants a Rust program around
  ours, and has WebKitGTK's problem on Linux.
- **The browser on every system, with no window of our own.** The least work,
  but a tab is easy to lose, EuroScope couldn't start it minimised, and closing
  it wouldn't stop Spyglass.
- **WebKitGTK on Linux.** One build can't serve the distributions that differ in
  its version, and it would tie our glibc 2.31 build to their libraries.

## Consequences

- WebView2 runs as several processes of its own, which take memory while the
  window shows. How much, with a sim running, is measured in the first step,
  before the rest is built on it.
- WebView2's static loader is built with Microsoft's compiler. Its objects are
  ordinary ones, which our linker should take; the first step proves it.
- A page is only as current as the web view: WebView2 updates itself, but
  WKWebView is as old as the Mac's system, back to macOS 12.
- The website's help and pictures, the installers and the Mac's launcher all
  speak of a terminal, and change in the release that has the window.

## Steps

Each is a pull request that leaves Spyglass working. The terminal stays the
default until the last.

1. **Prove the hosts.** `--window`, later also `ui on`, opens an empty page on Windows and the Mac,
   the loop moves to its own thread, and the cost is measured beside MSFS.
2. **The messages.** `uiState` and `uiRequest`, answered by the controller and
   tested on the host.
3. **The page, without the map:** the camera, the aircraft nearby, the saved
   views, the settings and the log, light and dark.
4. **The map**, with Hide map and Show map, and its four ranges.
5. **Linux in the browser**, and importing and exporting views (ADR 0020).
6. **The window becomes the default**, with the installers, the help and the
   website.
