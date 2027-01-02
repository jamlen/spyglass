# 0013: The EuroScope plugin sends requests by id; the app answers with status

- Status: Proposed
- Date: 2026-12-15
- Supersedes: ADR 0002's message table and rule 7, for the EuroScope plugin

## Context

ADR 0002 planned the EuroScope plugin's link when the plugin was to be the
companion's whole front end: it sent target positions, commands, camera
modes and vantage points, and showed the camera's state. Since then the
console took the commands (ADR 0007), the session decides the target from
any source (ADR 0005 rules 3–5, ADR 0009), and both sims find the target
by callsign themselves (ADR 0005 rule 1). The plugin no longer needs to
send positions.

EuroScope tells a plugin about clicks only on objects the plugin draws, not
on its own aircraft, and has no "selection changed" callback. The spike
(`spike/es-plugin`, findings P7 to P11) found:

- A mouse hook on EuroScope's own thread sees every click with Ctrl's state,
  including a Ctrl+click on the aircraft already selected, which leaves the
  selection unchanged. Reading the mouse button on each poll missed every
  click.
- EuroScope changes the selection 108 to 154 ms after the press, probably on
  release, and a radar refresh can come in between. The selection seen just
  after the press is not yet the click's result.
- Nothing in normal use clears the selection, so "none" can't come from it.

What the user wants from EuroScope (issue #36):

- Track an aircraft from the radar screen by Ctrl+clicking it, and stop by
  Ctrl+clicking it again.
- Every console command but `quit` after `.spyglass`, such as
  `.spyglass track <callsign>` or `.spyglass autozoom spotter`, answered in
  EuroScope like the console's commands. `quit` stays with the console, so
  EuroScope can't close Spyglass.
- What Spyglass follows, and when it isn't running, said in Spyglass's own
  message tab rather than drawn on the radar screen, where it covers
  EuroScope's menus.

The X-Plane link keeps a lost datagram harmless by sending snapshots with
ids (ADR 0011). This link does the same.

## Decision

1. **Two snapshots, as ADR 0011 rule 1.** The plugin sends `esRequest` to
   the app on loopback UDP port 52703; the app answers `esStatus` to the
   address it came from. Each replaces the previous one. Both carry `v`,
   `type` and `seq` (ADR 0002 rule 5).
2. **`esRequest` carries the user's latest request, with an id, until the
   app answers it.** A request is a console command with its arguments:
   `track` with a callsign, `autozoom` with its setting, `cinematic` with
   on or off and maybe a speed, `voice` with on or off and maybe a time
   (ADR 0023), `range` with a distance, `ui` with on or off (ADR 0021 rule 9),
   `label` with which aircraft or which look (ADR 0015), `position` with a
   latitude, a longitude and maybe an
   altitude, `positionSave`,
   `positionLoad`, `positionDefault` or `positionDelete` with a view's name
   and maybe an ICAO, `positionRename` with those and the new name,
   `positionList` with maybe an ICAO, `acquire` with
   maybe a view's name and ICAO (issue #44), or `release`, `none`, `reset`
   or `status`. The schema requires each argument for its
   own kind and refuses it for any other. The plugin answers `help`,
   `radar` (rule 10) and `click` (rule 12) itself, `help` with the
   console's help less `quit` plus `radar` and `click`, and refuses `quit`. A line typed in the plugin's own
   message tab needs no `.spyglass`: EuroScope hands it over as a private chat to the tab (spike finding P12). The plugin raises the id for each one: a dot-command,
   or a Ctrl+click on an aircraft, which the core turns into `track` or
   `none` (issue #36). Ids start above the plugin's load time in ms since
   the epoch, so a reloaded plugin's are new. Once `esStatus` says the app
   answered the id, the snapshot carries the id without the request. It
   is sent at once on a new request, and at least once a second.
   It also carries the process id of its EuroScope (rule 9), and who transmits, when the RDF plugin is loaded (ADR 0023 rule 9).
3. **The app carries out a request whose id isn't the last it carried
   out.** A resent snapshot changes nothing. A request is a command from
   the EuroScope source: `track` and `none` choose through the session as
   `Source::EuroScope`, even when they repeat its last choice, and the
   others do what the console's do. A restarted app
   doesn't repeat a request it already answered, because that is no longer
   sent.
4. **The app answers each request in EuroScope.** `esStatus` carries the
   id last carried out, and a message id with its lines: the answers to the
   plugin's requests (the lines the console would show) and the app's
   notices, but not the answers to console commands. The plugin shows the
   lines when the message id changes, except in its first status after
   loading. Message ids start above the app's start time in ms, so a
   restarted app's are new. A status carries the latest lines until the
   next, so lines in a status that is lost and replaced go unshown.
5. **`esStatus` carries the aircraft followed.** The plugin uses it to
   tell a Ctrl+click that stops following from one that tracks.
   `.spyglass status` asks the app what it follows. It also carries the
   held camera's place and heading, which the plugin draws on the radar
   screen: a ring where the camera is, and a line the way it looks, to the
   aircraft followed when EuroScope shows it. It carries the saved views
   within 15 km of the camera too, at most 16 so a status stays one
   datagram, each marked active when the held camera is at it; the plugin
   draws each with its name, and the active one green and filled. Nothing
   else is drawn, so EuroScope's menus stay clear. A Ctrl+click on a view's
   mark asks `positionLoad` for it (rule 8). The app
   sends a status at once with new lines, after 250 ms when only the rest
   changed, and at least once a second. The plugin formats nothing about
   the camera itself.
6. **Liveness.** The app takes the plugin as gone after 5 s without an
   `esRequest`, and clears the target it chose (ADR 0009). EuroScope can
   hold its thread, and so the plugin, for about 4 s; 3 s dropped the
   aircraft followed on approach twice on 17-Dec. The plugin logs each gap
   over 2 s between its timer ticks. The plugin says
   "Spyglass stopped answering" after 3 s without an `esStatus`, and
   "connected to Spyglass" when it is heard again.
7. **The plugin is a core and an adapter,** as the X-Plane plugin is (ADR
   0008 rule 5): a portable core, tested on the host, decides the requests
   and what to show; a thin x86 adapter on the EuroScope SDK polls the
   selection (spike findings P3 and P6) on each radar refresh and timer,
   and takes the commands.
   `scripts/check.sh` cross-builds it.
8. **Ctrl+click is seen through a mouse hook** (`SetWindowsHookEx`,
   `WH_MOUSE`) on EuroScope's own thread, set when the plugin loads and
   removed when it unloads. A left press with Ctrl held is a Ctrl+click
   (rule 12 lets the user choose another key). Its aircraft is the one selected at the first poll after the button is
   released, whether or not the selection changed. The adapter only reports
   the press, the release and the selection; the core decides what they
   mean. Each saved view's mark, square and name, is a screen object, so
   EuroScope reports a press on it (`OnButtonDownScreenObject`, which comes
   before the release's poll). A Ctrl+click there loads the view, unless an
   aircraft is on the view: one whose symbol is within 8 px of the press,
   which the adapter finds, or one the click selects. The aircraft wins,
   because the mark may keep the click from EuroScope's selection.
9. **The plugin starts the app if it isn't running.** When it has heard no
   `esStatus` 3 s after loading, it starts the `spyglass.exe` the installer
   recorded (ADR 0016 rule 6), minimised and without taking the focus. It
   does so once per load, so an app the user closes stays closed.
   With no installed app, or if it can't be started, the message tab says so.
   **An app that EuroScope started closes with it.** The plugin passes
   EuroScope's process id in `--euroscope=`, and each `esRequest` carries its
   own. Once every EuroScope process the app knows of has ended, it stops as
   `quit` does, giving the camera back. It watches the processes, so a crash
   counts too, and a EuroScope that is only busy, or has only unloaded the
   plugin, doesn't. An app the user started stays open, as it also works
   without EuroScope.
10. **`radar off` hides everything the plugin draws,** and `radar on` shows it
    again, as the marks can distract a controller. The plugin answers it
    itself, so it works without the app, and the console refuses it. Hidden
    marks can't be clicked, so a Ctrl+click is always on the aircraft; the
    refreshes that read it carry on. It is on until turned off, and kept in
    `%LOCALAPPDATA%\Spyglass\euroscope.ini`, not EuroScope's own settings,
    which EuroScope saves only when the user agrees to.

11. **Each EuroScope is answered on its own.** Several can run at once, such
   as one for the air and one for the ground. The app tells them apart by
   the UDP port they send from, and keeps each one's last request, lines
   and status. A request's answer goes to the EuroScope that made it, and
   notices go to all. For the target they are one source (ADR 0009): the
   latest choice from any wins, and it is cleared once the last has gone.
12. **The user can choose the key for Ctrl+click.** Many controllers use Ctrl
    for push-to-talk, so a plain click made while talking would move the
    camera. `click ctrl|alt|shift` sets the key, which the plugin answers and
    keeps itself, as it does `radar`. It is Ctrl until changed. Only keys that
    type nothing are offered. Other keys held at the same time don't matter,
    so Alt+click works while talking on Ctrl. EuroScopes already open keep the
    key they loaded with.

## Alternatives rejected

- **Following every selection.** It needs no hook, but the controller
  selects aircraft all the time to work them, and the camera would jump
  with each.
- **A tag menu item ("Spyglass: track").** It uses EuroScope's own plugin
  interface, but takes two clicks and only works once the user adds the
  item to each tag and list layout. It stays open if the hook ever fails.
- **Reading the click's result on the first poll after the press.** A
  refresh can come before EuroScope changes the selection (finding P11).

- **Sending the selection, as the browser source will.** The app would
  follow every selection, and a resent selection would undo a later
  `track` typed in the console. Requests by id also carry the commands.
- **Sending the typed line for the app to parse.** It needs no new request
  kinds, but the wire would carry free text instead of a shape the schema
  checks (ADR 0002 rule 3).
- **Commands acknowledged and resent (ADR 0002 rule 6).** It needs a resend
  timer and an abandon rule on the plugin's side; an id in a snapshot gives
  the same without them.
- **Carrying the request in every snapshot, and ids from 1.** A restarted
  app would carry out the plugin's last request again, and a reloaded
  plugin's id 1 could match the last id the app carried out.
- **The plugin formats the status from the camera's state.** It would copy
  the console's wording into a second place, which would drift.
- **Closing the app when the link goes quiet.** It needs no process ids, but
  EuroScope can hold its thread for seconds (rule 6), and the app would close
  under a EuroScope still in use.
- **The plugin asking the app to close as it unloads.** A EuroScope that
  crashes or is ended sends nothing, and the app would stay.
- **A status line drawn on the radar screen.** It showed what Spyglass
  followed at a glance, but it covered EuroScope's own menu bar, and the
  message tab already says each change.

## Consequences

- The app listens on a second port, 52703.
- A request made while the app isn't running is carried out when it
  starts; the plugin says the request waits. That includes one made while
  the plugin is starting it.
- A new request replaces an unanswered one: this suits a person clicking,
  not a script.
- The plugin depends on a Windows hook rather than only on the EuroScope
  SDK. If the hook can't be set, the plugin says so and the dot-commands
  still work.
- That EuroScope selects on release is not yet confirmed; the plugin logs
  the press, the release and the selection so the first run shows it. If
  EuroScope ever uses Ctrl+click itself, the two would clash.
