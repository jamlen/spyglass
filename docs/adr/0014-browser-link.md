# 0014: The browser extension sends its selection over a loopback WebSocket, checked by origin

- Status: Proposed
- Date: 2026-12-17
- Supersedes: ADR 0005 rule 8's pairing token and configurable port, rule 9's
  message names, rule 6's one reader written for each site, and rule 10's
  extension that only selects
- Supplements: ADR 0005 rules 6–10

## Context

ADR 0005 decides the browser source's shape: one Manifest V3 extension with
a reader per site, a reader that reports when it can't read, a loopback
WebSocket, schema-generated types, and an extension that only selects. It
was written for a C# companion with a tray. Spyglass is now a C++ console
app (ADRs 0007 and 0008) that runs its links from one loop, polling
non-blocking UDP sockets. It has no WebSocket library and no tray to show a
pairing token in.

What the user wants from the browser (issue #42):

- Following only while it is switched on, from the extension's badge. On
  the radar site an aircraft is mostly clicked to look at it, unlike a
  deliberate Ctrl+click in EuroScope.
- A badge with three states: inactive (switched off), active but not
  tracking, and tracking. The tooltip says why when active but not tracking.
- The camera, its line to the aircraft and the saved views on the website's
  map, as the EuroScope plugin draws them (28-Dec; at first, nothing was to be
  shown on the websites). The extension is loaded
  unpacked until the installer (#23) publishes it to the Chrome Web Store.
- The supported websites are configurable (26-Dec): the user adds, changes and
  switches off sites without a new version of the extension.
- The toolbar button opens a menu (27-Dec), to switch tracking on, set the
  auto-zoom and the labels, acquire and release the camera, and pick and save
  positions.

A browser can't use UDP. Since Chrome 116, a WebSocket keeps an extension's
service worker alive while messages pass within 30 s; without one, the
worker is stopped after 30 s idle.

## Decision

1. **One WebSocket on `127.0.0.1:52701`.** Spyglass listens on loopback
   only. While following is switched on or its menu is open, the extension's background service
   worker holds one connection, and tries every 2 s while it has none. A new
   connection replaces the one before once its handshake is accepted, so a
   reloaded extension takes over at once and a web page can't. An alarm every
   30 s restarts a worker that Chrome stopped while Spyglass wasn't running.
   The manifest sets `minimum_chrome_version` 120, the first with such short
   alarms.
2. **Spyglass accepts only its own extension's origin.** The handshake must
   carry `Origin: chrome-extension://<id>`, where `<id>` is the extension's
   fixed id. It has two, both built into Spyglass. The manifest's `key` fixes
   the one for an unpacked load, the same on every PC. The Chrome Web Store
   gives the published extension the other. Any other origin, or none, is refused with `403` and logged. There is no pairing token.
3. **Two snapshots, as ADR 0011 rule 1.** The extension sends
   `browserSelection`: the selected callsign or none, the site, and the
   reader's state. While following is switched off, connected only for its
   menu, it sends none.
   Spyglass answers `browserStatus`: the browser's aircraft while the camera
   follows it and, if not, a short line saying why, made by Spyglass, and what
   the menu shows (rule 11). Each is sent on a change (a status at most every
   50 ms) and at least once a second, which keeps the worker alive and
   serves as the heartbeat. Both carry `v`, `type` and `seq` (ADR 0002
   rule 5).
4. **Spyglass takes the selection when it changes.** While following is on,
   a new callsign chooses through the session as `Source::Browser`.
   Switching following on takes the callsign selected then. Switching it
   off, or the selection becoming none, clears
   the target the browser chose (ADR 0009). A resent snapshot changes nothing, so it can't undo a later
   `track` typed in the console. Spyglass shows each change in its console,
   such as "Browser: track BAW31A".
5. **A reader that can't read changes nothing.** A `broken` reader state
   leaves the target as it was. Spyglass logs it and says so in the console,
   and the extension says so in the tooltip (ADR 0005 rule 7).
6. **The extension draws the badge from what it knows and the status.**
   Switched off: inactive. Switched on: tracking when the status says the
   camera follows the browser's aircraft, otherwise active but not tracking,
   with the tooltip giving the first reason that applies: Spyglass isn't
   running (no connection, or 3 s without a `browserStatus`), the reader
   can't read the page, no aircraft is selected, or the status's line.
7. **Liveness.** Spyglass takes the browser as gone when the connection
   closes or after 3 s without a `browserSelection`, and clears the target
   it chose (ADR 0009).
8. **Spyglass's WebSocket server is its own, without I/O.** A portable core,
   tested on the host, takes bytes in and gives bytes out: the opening
   handshake (with SHA-1 and Base64 for `Sec-WebSocket-Accept`), masked text
   frames from the client, ping and pong, and close. It refuses binary,
   fragmented or extension frames, and any frame over 64 KiB, by closing the
   connection. The Winsock adapter in the composition root polls a
   non-blocking listening socket and the one connection in the existing
   loop, as it does the UDP sockets.
9. **The extension is built and checked like the rest.** It lives in
   `browser/`, in TypeScript, with its message types generated from
   `protocol/schema/` by `protocol/generate.sh`. `scripts/check.sh` type
   checks and tests it, and fails when the generated types are stale.
10. **A site is settings, not code.** One reader serves every site. A site is a
    name, a host (or `*.` and a host), a CSS selector for the panel that is
    there only while an aircraft is selected, one for the callsign inside it,
    and optionally a regular expression that picks the callsign out of that
    text.
    - vatsim-radar.com is built in. The user can change it, as when a release
      renames its classes, put it back, or switch it off.
    - The extension's settings page adds, changes, switches off and removes
      sites, and shows what each one's open page reads as now. They are kept
      in `chrome.storage.local`.
    - Chrome asks the user to allow each added site (`optional_host_permissions`),
      and only https sites can be added. The permission is given back when the
      site is removed.
    - No panel is "none". A panel without a callsign for 2 s is `broken`.
11. **The toolbar button opens a menu, and Spyglass owns what it shows.** It
    switches tracking on and off, acquires and releases the camera, moves it to
    a saved view (issue #44), saves the camera's view under a name, and sets the
    auto-zoom and the labels (ADR 0015).
    - Each choice is sent once, as a `browserRequest`. It does what the same
      command typed in the console does, and is shown there. Nothing is resent:
      the link is reliable, and a request that outlived a restart of Spyglass
      would be a surprise.
    - The menu shows the state in `browserStatus`, never its own copy, so it is
      right when EuroScope or the console changed something. The status also
      carries Spyglass's answer to the last request for 10 s, which says why
      one was refused.
    - The extension keeps none of these settings.
12. **The cameras are drawn on VATSIM Radar's map.** While tracking is on, it
    shows the held camera with a dotted line to the aircraft followed, or a
    short one along its heading, and the saved views, in the EuroScope plugin's
    colours. Views hide when the map is zoomed far out. `browserStatus` carries
    the places; the extension keeps none.
    - A map has no selector to configure, so this is code for the one site. It
      doesn't change what rule 10 does for the others.
    - The site doesn't hand out its map. A script in the page's own world finds
      it among the site's Vue components and asks it only where a place is on
      the screen. A second script, in the extension's world, draws an SVG that
      takes no clicks. If a release of the site moves the map, the drawing is
      gone, the page's console says so, and following still works.

## Alternatives rejected

- **A pairing token as well as the origin check.** A web page can't set its
  own `Origin`, so the check alone stops pages. A token would only stop
  other programs on the PC, which can already send to Spyglass's UDP ports
  without one. It would cost an options page and a step for the user.
- **A WebSocket library.** Those that cross-build with clang-cl run their
  own threads (IXWebSocket, CivetWeb) or bring Asio or Boost (WebSocket++,
  Beast), where Spyglass polls everything from one loop. Mongoose fits the
  loop but is GPL. One loopback client with small text messages needs only a
  small part of the protocol.
- **HTTP requests from the extension every second.** No frame parsing, but
  nothing keeps the worker alive between requests, and Spyglass couldn't
  send a change until the next request.
- **Selecting by requests with ids, as the EuroScope link does (ADR 0013).** EuroScope's
  Ctrl+click is an action, which a click on the aircraft already followed
  must repeat. The browser's selection is state: adopting it on a change is
  enough, and a restarted Spyglass taking the current selection is what the
  user wants while following is on.
- **A reader written for each site**, as ADR 0005 rule 6 had it. Every site,
  and every change to a site's markup, would need a new version of the
  extension. vatsim-radar.com's reader only ever needed two selectors.
- **Letting the user write a script for a site.** It would read any site, but
  Manifest V3 allows it only through `userScripts` with an extra switch in the
  browser, and the Chrome Web Store reviews it more strictly.
- **Staying connected while following is switched off and the menu is closed.**
  It would keep the worker running, and trying to connect, all the time.
- **Native messaging.** As ADR 0005: a separate host program registered for
  each browser, which would still relay to Spyglass.

## Consequences

- Spyglass listens on a third port, 52701, which is TCP where the others are
  UDP.
- A site that never shows the callsign as text, such as one drawn wholly on a
  canvas, can't be added.
- An added site's terms of use are for the user to check.
- A browser with both copies of the extension, unpacked and from the store, has
  two that take the one connection from each other. The user removes one.
- Chrome's Local Network Access restrictions are still changing. The manifest
  asks for `ws://127.0.0.1:52701/*` as a host permission, and the first run
  on the PC checks that the connection needs no prompt.
- Writing the protocol is ours to maintain, but it is small and fixed, and
  its core is tested against the examples in RFC 6455.
