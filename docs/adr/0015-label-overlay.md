# 0015: The labels are drawn in the sim's own picture, or in Spyglass's own window over it

- Status: Proposed
- Date: 2026-12-26
- Supplements: ADR 0011, ADR 0013 rule 2

## Context

The user wants a label on the followed aircraft in the sim's picture, like
Flightradar24's AR view: callsign, airline, route with cities, aircraft type
and distance, with a pointer to the aircraft. It must be asked for: xPilot
already draws simple tags in X-Plane.

- **The user streams the sim**, capturing it alone: MSFS at first, and X-Plane
  too since 2026-12-30. Another program's window over it isn't in the stream.
- **MSFS 2024** gives an outside program no way to draw in its picture
  itself.
  `SimConnect_Text` is
  [documented](https://docs.flightsimulator.com/html/Programming_Tools/SimConnect/API_Reference/General/SimConnect_Text.htm)
  as deprecated and unusable since MSFS 2020, and
  [users report](https://forums.flightsimulator.com/t/vatsim-ivao-lnm-etc-all-need-their-simconnect-injected-aircraft-to-show-labels/362824)
  that its own nameplates leave out aircraft injected over SimConnect, as
  VATSIM's are. An HTML panel in the Community folder is drawn in the
  picture, and SimConnect can send it messages (CommBus). A test in MSFS
  2024 on 2026-12-26 showed that such a panel can cover the whole picture
  with only the label visible, lets clicks through to the cockpit, is in the
  stream, and got all of 30 messages a second, about 0.1 s there and back.
- **X-Plane** lets a plugin
  [draw 2-D labels over aircraft](https://developer.x-plane.com/code-sample/coachmarks),
  with its own text and drawing calls.

Spyglass aims the camera, so it already knows where the aircraft is in the
picture: near the middle, moved by the look keys' nudge (ADR 0012), and
elsewhere while the camera glides to it.

## Decision

1. **In MSFS, a panel draws the label** (`spyglass/msfs/panel`), when it is
   installed and open. **In X-Plane, Spyglass's plugin draws it** (rule 15).
   **Otherwise it is in a window of `spyglass.exe`'s own** laid over the sim's window, one for each label:
   layered (per-pixel alpha), taking no clicks and never the focus. The
   console says which.
2. **It is off until `labels on`**, in the console or after `.spyglass`
   (`label`, its first name, still works), which is kept between runs. It is
   shown only while the camera is held and the sim shows the aircraft.
3. **It goes under the aircraft**, clear of its wheels, with a pointer up to
   it; xPilot's tag has the space above. With no room below, it goes over
   the aircraft. It stays inside the sim's picture.
4. **Spyglass's windows sit just above the sim's window in the stacking order**, so a window
   over the sim covers the labels too. They are topmost only while the sim is the
   window in front, or is topmost itself.
5. **The route and type come from EuroScope's flight plan.** `esRequest`
   carries an optional `flight` for the aircraft `esStatus` says is
   followed. **When EuroScope gives no route, it comes from
   [VATSIM's public data](https://forums.vatsim.net/topic/29914-datafeed-urls)**,
   as when flying with no EuroScope. Spyglass downloads the list of all
   pilots (about 0.5 MB) from `data.vatsim.net`, on a thread of its own, only
   while the label is on and lacks a route or an airline's name: once for each
   aircraft followed, and at most once a minute. The request names no aircraft or user. With no
   plan in either, the label leaves out the route and uses the sim's aircraft
   type; `status` says why. The type is shown as its code (`A388`),
   to keep the card small. The altitude above sea level is the sim's.
6. **Names come from tables in `spyglass/label/`:** airports from
   OurAirports (public domain), airlines by hand.
   The airline's logo is shown when `%LOCALAPPDATA%\Spyglass\logos` has
   `<ICAO designator>.png`, and its name in text otherwise. An airline
   not in the table gets the radio callsign from the flight plan's remarks on
   VATSIM (`CALLSIGN/HOLIDAY`, `CS=HOLIDAY`), if the pilot gave one, or else
   the logo or name of the operator there (`OPR/BAW`). With none of these, the
   callsign has the whole width, not an empty box. The panel gets names in
   plain letters (`Kittila`), as MSFS drew a box for `ä`. The panel can't
   read that folder, so its installer copies them into its package. Logos are
   trademarks, so none are committed or shipped; `label/tools/logos` makes a
   set for the user's own use from the Soaring Symbols npm package.
7. **The rig says where the aircraft is in the view**, from the aim and zoom
   it gave that frame, and the target report carries it (`rightShare`,
   `upShare`), ten times a second. The label stays with the aircraft while a
   look key moves it, and is hidden when it is out of view. **While the
   camera goes to a new aircraft there is no label**, until it has settled
   there: the label lags the picture by about 0.1 s, so it jumped about
   during the swing (seen in MSFS on 2026-12-26). With `cinematic off` the
   camera cuts to the new aircraft, and the labels are gone for about 0.25 s,
   so they come back in place instead of sweeping across the picture.
8. **`labels all` also labels every other aircraft within 3 NM of the
   camera**, parked ones too, that is in the picture, **and those flying within
   10 NM**, so that arrivals are labelled from about where they join final (3 NM
   was too late, jamlen, 2026-12-28). One counts as flying from 40 m/s until
   it is slower than 30, worked out alike for both sims. The followed aircraft
   keeps its card; the others get a small tag with callsign, type, route and
   altitude. **No tag covers another or the card**: those flying come first, then
   the nearest, a tag goes under its aircraft or else over it, and one with
   no room is left out; at most 30 are shown.
   MSFS lists aircraft around the user's own, so Spyglass asks for a circle
   that reaches the camera, every 2 s, and follows those near it every frame.
   A tag is put where its aircraft will be in the picture 0.12 s later, to make
   up for the lag: the aircraft flies on, and the camera goes on with its pan or
   zoom, or stops, as `rig::Rig::soon` works out. So does the followed
   aircraft's card. The routes come from VATSIM's list, at most 5 minutes old.
   The user's own aircraft has no tag, as MSFS doesn't know its callsign.
   **In X-Plane, the plugin works this out**, with the same code
   (`sim/neighbours.h`), from X-Plane's TCAS targets, every frame. The intent
   asks for them (`others`: `all` or `active`) and `xplaneState` carries the
   nearest 40 in the view, 20 times a second while it does: a full one is
   under 8 KB (ADR 0002 rule 2). When Spyglass's windows draw them, that is where they
   will be 0.06 s later: the windows glide to each new place until the next is due, as the panel does. In
   steps they were seen to follow a pan unevenly (X-Plane, 2026-12-28). An older plugin
   ignores `others`: the followed aircraft alone then has a label, and the
   console and the browser extension's menu say to update the plugin.
   There are no tags while the camera goes to a new aircraft (rule 7).
9. **`labels active` is `labels all` without the parked aircraft.** An aircraft
   is active once it has moved 15 m, as in a push back, and for 5 minutes
   after it last did, so one holding short keeps its tag. Movement is worked
   out from positions, as injected traffic may not report its speed. An
   aircraft already stopped when the labels are turned on counts as parked
   until it moves. The followed aircraft always has its card.
10. **The labels are dark at night** (`labels auto`): when the sun is more than
    4° below the horizon where the camera is, by the sim's own time, or the
    real time in X-Plane, whose plugin doesn't send it. Spyglass works out the
    sun's height itself, as MSFS's `TIME OF DAY` is
    [reported as wrong](https://devsupport.flightsimulator.com/t/e-time-of-day-produces-incorrect-results/11542).
    `labels day` and `labels night` fix the look. A logo keeps a grey
    background, as many logos are dark.
11. **`label/` decides, `overlay/` and the panel draw**: the text, size and
   placement are portable and tested on the host; the Win32, GDI+, OpenGL and
   JavaScript parts are thin.
12. **Spyglass and the panel talk over CommBus**, in JSON. The panel says once
    a second how large the picture is (0 by 0 while it is closed); quiet for
    3.5 s, it is taken as gone. Spyglass sends the card and its place in
    pixels when they change, and each second. The panel glides between places,
    and hides a label it stops hearing about.
13. **The panel opens by itself.** While the labels are on and the camera is
    held, Spyglass asks for it every 2 s until it is open. A closed panel's
    page doesn't run, so the one asked is MSFS's toolbar: the panel's icon
    loads a small module into it, which calls `TOOLBAR_BUTTON_TOGGLE`. Other
    add-ons do the same in MSFS 2024, but neither is documented, so an update
    of MSFS may stop it; a click on the icon still works. Closing the panel
    while the labels are on only has it open again: `labels off` hides them.
    With no panel after 6 s, Spyglass uses its own window.
14. **`labels radar` shows a controller's label instead**, on the same aircraft
    as the card and tags would be, and `labels card` goes back. Asked for by a
    controller on 2026-12-28, after the labels of the remote tower centre in
    Bodø: a box with callsign and wake category, altitude in hundreds of feet
    with an arrow while it climbs or descends, type, and distance from the
    camera, and a line to the aircraft. The followed aircraft's box has a thick
    yellow border, the others' a thin grey one. Either command turns the labels
    on if they are off. The style is kept between runs, in
    `%LOCALAPPDATA%\Spyglass\label-style.txt`; so are which aircraft have a label
    and the light or dark look.
    - The altitude is the sim's, above sea level, so it is always `A` and never
      a flight level.
    - The arrow is worked out from altitudes 3 s apart, from 200 ft a minute, as
      injected traffic may not report its climb.
    - The wake category is EuroScope's (`wake` in `esRequest`), or else that of
      the flight plan on VATSIM; without either it is left out.
    - A box goes above its aircraft to the left, or else to another side, and
      none covers another.

15. **X-Plane's plugin draws the labels in X-Plane's own picture**, so a stream
    of X-Plane has them. Asked for on 2026-12-30.
    - It uses the same code as Spyglass's window: `label/` for the text and the
      places, and `overlay/`'s GDI+ drawing (`draw.h`) for each label's picture,
      which goes in an OpenGL texture. So all the styles look the same, and
      logos come straight from `%LOCALAPPDATA%\Spyglass\logos`.
    - The app sends `xplaneLabels`: the style, day or night, and what it knows of
      each flight (route, type, wake category, airline). It sends it when it changes
      and once a second. The plugin knows the rest: the altitude, the distance and
      the place.
    - **The place comes from X-Plane's own matrices** for that frame, as in
      [X-Plane's sample](https://developer.x-plane.com/code-sample/coachmarks), so
      it is right for any field of view, zoom and window shape, and has no lag to
      make up for. Working it out from a view width put the labels too low when
      that was MSFS's.
    - `xplaneState` says whether the plugin draws them (`drawsLabels`). If not,
      as with an older plugin, Spyglass's window does, and the console says that a
      stream leaves it out.
    - The drawing callback is there only while there are labels, and draws at most two
      labels' pictures anew in a frame. Each label's texture is bound with OpenGL's own call as
      well as X-Plane's, which seems to skip the texture it bound last: a label alone in
      the picture vanished (2026-12-30). They are under X-Plane's windows, and not in VR.

## Alternatives rejected

- **The radar style by itself when EuroScope is connected.** Which label a
  controller wants is a preference, so it is a command. It may come later as a
  setting.
- **Only Spyglass's own window.** Simpler, with nothing to install, but a
  stream of MSFS leaves it out.
- **A browser source for OBS.** It would be in the stream whatever is
  captured, but a third drawing of the label, and not on the user's screen.
- **X-Plane's own text and boxes in its plugin.** Its one fixed-width font and
  dark box can't draw the card, and a third drawing would have to be kept the same.
- **Sending the labels' pictures to X-Plane's plugin.** They are far too large for a
  datagram, and the plugin can draw them itself with the same code.
- **Looking one aircraft up at VATSIM.** Its public data is one list; the
  whole of it also hides which aircraft is followed.
- **The full card on every aircraft.** The user chose the small tag from a
  mock-up: cards cover far more of the picture and hide each other sooner.
- **Always topmost.** It would cover EuroScope and anything else put over
  the sim on the same screen.

## Consequences

- Spyglass uses the internet for the first time, for the route alone.
- The label is drawn by two pieces of code, GDI+'s and the MSFS panel's, which have to look the same.
- The panel is built on the user's PC by the MSFS SDK's package tool, as its
  `.spb` can't be made elsewhere, and MSFS must be restarted after it is installed.
- X-Plane's TCAS has room for 63 other aircraft, so at a very busy airport
  some have no tag.
- A tag shows on an aircraft hidden behind a building or a hill: Spyglass
  can't tell.
- How large a CommBus message may be isn't documented; a picture full of tags
  makes one under 8 KB. Not yet tried in MSFS.
- MSFS shows the panel while Spyglass holds the camera (seen on 2026-12-26).
- In Spyglass's window, the label isn't in VR, nor in the sims' own
  screenshots.
- A sim in exclusive full screen may hide it; windowed or borderless is the
  safe choice. Not yet tried in either sim.
- `esRequest`'s schema refuses unknown fields, so an older app drops a newer
  plugin's requests: the app and the EuroScope plugin are updated together. So is the
  X-Plane plugin: `xplaneState` gained fields, and the label needs them.
- The X-Plane plugin loads GDI+ on Windows. It draws nothing on Mac and Linux, where
  there are no labels yet (ADR 0016 rule 2).
- MSFS's field of view is vertical and the rig's view width is for 16:10
  (`kViewWidthPerRange`), so the label's place is worked out from the
  picture's height in MSFS and its width in X-Plane.
- In MSFS the zoom divides the angle of view, not its width. Zoomed out, the
  picture takes in up to a quarter more than the rig counts, so where an
  aircraft is in it is worked out from the angle (`viewWidthPerRangeAt`).
  Labels away from the middle were too far out before that (seen in MSFS on
  2026-12-28: about 60 pixels at 500 from the middle).
- Labels used to go ahead at the speed their aircraft last crossed the picture,
  so they overshot by about 10 pixels when a pan stopped, and slid back (seen in
  MSFS on 2026-12-28). The camera's coming moves are known, so now they stop
  with it. A key press can't be known in advance: a label still starts about
  0.1 s after the picture does.
