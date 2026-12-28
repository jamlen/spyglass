# Spike findings

What short experiments ("spikes") showed about MSFS 2024, EuroScope, X-Plane 12
and VATSIM Radar in December 2026, before Spyglass was written. The design
records in [`adr/`](adr/README.md) and some code comments cite them by number;
ADR 0001 calls 1 to 12 F1 to F12.

The spikes' code isn't in this repository (ADR 0017). The findings hold for the
versions tested, and an update can change them.

| Numbers | About |
|---|---|
| [1 to 20](#msfs-camera) | MSFS's camera, and finding aircraft in MSFS |
| [P1 to P16](#euroscope-plugin) | What a EuroScope plugin can see and draw |
| [X1 to X6](#x-plane-camera) | X-Plane's camera and its traffic |
| [R1 to R5](#vatsim-radar) | Reading the selected aircraft from vatsim-radar.com |

## MSFS camera

Can a program hold MSFS's camera at a fixed place and keep it aimed at a moving
aircraft, over SimConnect? In "targeted" runs MSFS aimed the camera at a point,
and in "rotation" runs the spike worked out the heading and pitch itself.

Runs on 2026-12-13 at EGCC, with the SDK from that date. Rows 1–6: aircraft
parked (2.1° nose up, bank 0.06°), camera 400 m away and 30 m up. Rows 7–9:
camera placed the same way relative to the aircraft when each run started,
then orbited at 5–1,850 m for 120 s at 10 Hz (1,200 sets per run).

| # | Run | Result |
|---|---|---|
| 1 | probe | WORLD Position is X = latitude, Y = longitude (degrees), Z = altitude (metres). |
| 2 | probe, rotation runs | **CameraGet returns Bank and Heading swapped.** `CameraSet` reads `Pbh` in the header's order; the readback puts heading in `Bank` and roll in `Heading`. |
| 3 | rotation `pbh` vs `phb` | `pbh` (header order): level, facing the aircraft (heading 270, roll 0.03°). `phb`: rolled 90° on its side, facing north. |
| 4 | probe, rotation `pbh` | Camera pitch is positive **down**, the same as the aircraft's `PLANE PITCH DEGREES`. |
| 5 | targeted, 1/10/30 Hz × 30 s | **Repeated sets didn't break the aim** (forum risk 1 not reproduced while parked). Position exact; pitch and heading within 0.01° of the computed aim; 0 exceptions. |
| 6 | targeted east vs south | **Targeted mode rolls with the aircraft's attitude** (forum risk 2). Viewed from the east, along the wing line, the aircraft's 2.1° nose-up showed as 1.76° camera roll; from the south, along the nose, 0.34°. |
| 7 | targeted, flying, bank 30–45° | **Confirmed: targeted mode uses the aircraft's up vector as the camera's up.** Camera roll swung from −40° to +42° as the view angle changed. Projecting the aircraft's up vector into the camera's image predicts it (r = 0.999, median difference 3.5°). Unusable for a spotter view. |
| 8 | rotation, flying, bank 23–26° | **Computed rotation holds a level horizon and tracks.** Camera roll ≤ 0.04°. Heading within 0.17° of the computed aim (median), 1.3° (p95), 4.1° (max, close passes, readback one tick behind); pitch within 0.08° (p95). 0 exceptions, no gaps. |
| 9 | rotation, paused 6.6 s | During a pause, sets kept succeeding with no exceptions; tracking resumed on unpause without re-acquiring. |
| 10 | rotation, pause and menu | Pausing changed nothing; the main menu draws over the spike's view. No status change, no exceptions. |
| 11 | rotation, view key | The sim switched to its own view for 0.1–0.2 s (seen as one or two readbacks near the aircraft); the next set took the camera back. No status change. The user can't leave the add-on camera with the view keys. |
| 12 | rotation, camera panel revoke | **Detectable.** Status went `ACQUIRED` → `NOT_ACQUIRED` at once, then `USER_DISABLED` 3 s later. Every later update raised a `CAMERA_API` exception (about one per tick), and the readback followed the user's own view. Calls still returned `S_OK`: failures arrive only as messages. `gameControlled` never changed in any run. |

`acquiredState` values (`SIMCONNECT_CAMERA_AVAILABILITY`): 0 `NOT_ACQUIRED`,
1 `ACQUIRED`, 2 `ACQUIRED_BY_OTHER`, 3 `USER_DISABLED`.

**Conclusion:** drive the camera with computed rotation (`ALL_ROTATION`, WORLD
position and rotation referential, Pbh in header order, roll 0) at 10 Hz, and
unswap Bank/Heading when reading it back. Subscribe to camera status: stop
sending on anything but `ACQUIRED`, and treat `CAMERA_API` exceptions as loss of
the camera. Give the user a release control, because the view keys can't take
the camera back while updates are flowing. Untested: `ACQUIRED_BY_OTHER` (a
second add-on taking the camera).

### Tracking another aircraft

Can the aircraft be found in the sim by its callsign, and followed smoothly?

Runs on 2026-12-13 at EDDF, with FSLTL injecting VATSIM traffic and the user's
aircraft parked. The camera was 150 m from the target where each run started,
or above the tower; 10 Hz, computed rotation.

| # | Run | Result |
|---|---|---|
| 13 | traffic, 34 aircraft | **FSLTL aircraft carry their callsign in ATC ID** (`BAW752`, `DLH595`, `THY91R`); ATC AIRLINE holds the radio callsign ("Speedbird"), not the ICAO code; ATC FLIGHT NUMBER is empty. Parked Asobo aircraft have generic IDs (`ASXGSA`). A by-type request that finds nothing still sends one reply with no data, which must be skipped. FSLTL was injecting VATSIM traffic, so **ATC ID is the VATSIM callsign**. Some sim static aircraft were also present. |
| 14 | track live: DLH595 taxiing 52 s; SVA212 rollout at 67 kt then taxi, 120 s | **Tracking a sim aircraft works.** Roll ≤ 0.07°, 0 exceptions, held throughout; the camera turned at most 0.4° per tick on the rollout. Looked smooth on screen. Target data arrived every tick except as in 15. |
| 15 | same runs | **The sim hitches after a big camera move.** In both runs, and only in the first 10 s after the camera jumped 1–2 km, target updates stopped for up to 1.9 s, then the aircraft jumped up to 50 m. Data is requested every visual frame, so no data means no frames: most likely scenery loading at the new viewpoint. |
| 16 | track from the tower, THY91R departing, 300 s | **`CameraGet` works before acquiring**, so the user's own camera can be captured as a vantage point. A low-level mouse hook zoomed with the wheel while the sim kept focus. |
| 17 | towers EDDF | **The facility API gives the tower's position but not its height.** RECV ids 28/29 are right for the 2024 header. TOWER_LATITUDE/LONGITUDE 50.045354, 8.558073; TOWER_ALTITUDE 107.2 m, only 2.5 m above the airport reference point (104.6 m), so ground level, not the cab. A tower vantage point needs a height above ground from config. Not yet checked: whether the position is the real tower. |
| 18 | track from the EDDF tower, pause menu opened twice, 300 s | **A sim menu rejects the camera without losing it.** While the menu was open, almost every update raised `CAMERA_API` (2,759 in total), but no status change arrived: `acquiredState` stayed 1. Target data kept arriving. On closing the menu, updates were accepted again with no re-acquire. So `CAMERA_API` alone means "not accepted right now", not "lost"; a real loss arrives as a status change (finding 12). The exceptions arrive unevenly, so a one-tick check flickers, so the spike waited for a quiet second. A later every-frame run at EDDF: target updates also arrived irregularly while the menu was open (two 100 ms timeouts), and on closing it the sim sent a status message repeating `acquiredState=1`, about 250 ms after the last rejection. The camera re-attached a quiet second later. That repeat may signal the end of a menu, but it didn't arrive in the first run. |
| 19 | towers EGCC; drone camera at the EGCC and EDDF towers | **The tower's position is right at both airports, its height isn't consistent.** EGCC: 53.361379, -2.271891 is the current tower (not the old one on Terminal 1); TOWER_ALTITUDE 127.2 m, between the cab (124.9 m, inside, where MSFS models the interior) and the roof (132.6 m). EDDF: the position is the real tower; TOWER_ALTITUDE is ground level and the roof is about 178 m (+71 m). So position can come from the sim, but cab and roof heights have to come from config. |
| 20 | track from the tower, a departure at ENGM, 10 Hz 56 s vs every frame 105 s | **Updating every frame is smoother at no visible cost.** The sim ran at 30 fps (30 target updates a second in both runs). At 10 Hz the camera turned up to 0.69° per update (p95 0.40°), one update per three frames. Every frame, it turned at most 0.16° (p95 0.13°), and only 3 of 3,120 updates were resends. No exceptions or roll (≤ 0.19°) in either; the sim's frame rate looked unaffected. Closest pass about 1,050 m, up to about 145 m/s. |

Never run: aiming at estimates between position reports 5 s apart, as EuroScope
gives them.

## EuroScope plugin

Does a plugin built on the Mac load, and can it see which aircraft is selected,
a Ctrl+click, typed commands and the user's airport? EuroScope has no
"selection changed" callback, so the spike polled on a timer and on each radar
refresh. `[PLG-…]` are lines from its log.

Checked on the Mac, 2026-12-14: the build is a 32-bit (i386) DLL. It exports
`EuroScopePlugInInit` and `EuroScopePlugInExit` under the MSVC-mangled names
the SDK header declares. It links against `EuroScopePlugInDll.dll` by MSVC
names, which shows the C++ ABI matches. Apart from that DLL it imports only
`KERNEL32` and `GDI32`, because the CRT is static.

| # | Run | Finding |
|---|---|---|
| P1 | PC, 2026-12-14 | The Mac-built DLL loads, gets the SMR display's radar screen, and unloads cleanly. ADR 0003 rule 6 holds. |
| P2 | PC, 2026-12-14 | Clicking from one aircraft to another logs one change (RUK31TD -> RYR89SB -> RUK31TD), never via `none`. So following a new aircraft needs no debounce, and the default view will not flash between aircraft. |
| P3 | PC, 2026-12-14 | Every change was first seen on a radar refresh, not the 1 s timer, so polling in `OnRefresh` picks up a new selection without the timer's delay. |
| P4 | PC, 2026-12-14 | The marker drags: 143 move events in one drag, and on release `ConvertCoordFromPixelToPosition` gave 51.882908, 0.241951 for pixel 882,666. Dragging a compass rose this way will work. |
| P5 | PC, 2026-12-14 | Nothing in normal use clears the selection: Esc only closes EuroScope's message box, and no `-> none` was logged in either run. So `none` is effectively only seen before the first selection, and the default view needs another trigger. |
| P6 | PC, 2026-12-14 | The selection survives unloading and reloading the plugin: 740 ms after reloading, the timer saw RUK31TD, before any radar screen existed. Polling on the timer covers the time before a screen opens. |
| P7 | PC, 2026-12-16 | Ctrl's state can be read when the selection changes: the first two changes logged `Ctrl down`, and the five plain clicks after them `Ctrl up`. Each was seen on a refresh, while Ctrl was still held. |
| P8 | PC, 2026-12-16 | Reading the mouse button on each poll missed every click: no `[PLG-CTRLCLICK]` line, even for Ctrl+clicks on the aircraft already selected. A click is shorter than the gap between polls, so the plugin now uses a mouse hook. |
| P9 | PC, 2026-12-16 | An aircraft can lose its radar target but stay selected by its flight plan (`RYR360X -> RYR360X (flight plan only)`). The plugin should treat that as the same aircraft, not a new selection. |
| P10 | PC, 2026-12-16 | The mouse hook works and sees Ctrl+click on the aircraft already selected: `Ctrl down`, then the selection `(unchanged)`, at 12156 ms (EZY58JX) and 19266 ms (TOM608). |
| P11 | PC, 2026-12-16 | A refresh can come between the press and EuroScope's selection change. At 27885 ms a Ctrl+click on BAW6823 was judged `(unchanged)` on a refresh 6 ms later, and the selection changed 128 ms after the press. Plain clicks changed it 108 to 154 ms after the press, about a click's length, so EuroScope probably selects on release (not yet checked). The first poll after the press is too early to read the result of a click. |
| P12 | PC, 2026-12-17 | A line typed in the plugin's own tab reaches it as a private chat to the tab's name: `autozoom off` gave `[PLG-PRIVATE] from XXX_OBS to Camera spike: autozoom off`. The Spyglass tab can take commands without `.spyglass`, by `OnCompilePrivateChat` with `to` equal to the plugin's name. Not yet known: whether EuroScope also sends that line to the network as a private message. |
| P13 | PC, 2026-12-17 | Observing shows in the facility, not the rating. As `XXX_OBS` the plugin saw facility 0 (not in the SDK's list), controller no, and rating 2: the rating is the user's own grade, which an observer keeps. So observing is facility 0. |
| P14 | PC, 2026-12-17 | EuroScope keeps its own dot-commands: `.center EGLL` and `.vis EGLL` never reached `OnCompileCommand`, while the misspelt `.centre EGCC`, which EuroScope doesn't know, did. But the keyboard hook saw both on Enter (`[PLG-ENTER] focus Edit, text ".center EGLL"`), so the plugin can read them from the chat line. |
| P15 | PC, 2026-12-17 | The runway dialog's active airports can be read while observing: `EGLL dep arr`, one airport, logged 440 ms after loading. |
| P16 | PC, 2026-12-17 | No radar screen was created in this run (no "radar screen created" line), so no `[PLG-CENTRE]` was logged: the plugin wasn't allowed to draw on the open display. So where the screen is centred wasn't found, and P14 makes it unneeded. |

## X-Plane camera

Where does the aiming have to run, and can a plugin find xPilot's aircraft by
callsign? `[XPS-…]` are lines from the spike's log.

| # | Run | Finding |
|---|---|---|
| X1 | PC, 2026-12-14, Heathrow tower, BAW31A | **The aim has to be recomputed every frame inside X-Plane.** BAW31A took off past the tower at 780 m, the aim turning at up to 11.8°/s. Every frame at 60 fps, the aim moved at most 0.16° per frame. Replaying the same frames with the aim held (frame-2282 CSV), 30 Hz jumps up to 0.33° every other frame and 10 Hz up to 0.75° ten times a second, lagging up to 0.25° and 0.66°. The camera was zoomed to about 8 at the time, which magnifies each jump eight times on screen. A separate program sending poses would do worse than these held runs, because loopback messages don't arrive in step with X-Plane's frames. This matches MSFS (spike finding 20: 0.16° every frame against 0.69° at 10 Hz). Earlier runs: 30 Hz held on EZY41PR, 6–10 km away at up to 1.3°/s, stayed within 0.024°. |
| X2 | PC, 2026-12-14, Heathrow and Gatwick | `flight_id` holds the VATSIM callsign for every one of 23 xPilot targets (EZY55LP, BAW206E, SHT5W…), with the ICAO type in `icao_type`. None was longer than 7 characters, so truncation is untested. The Mode S ids are slot numbers xPilot assigns (000001, 000002…), not real codes, so the callsign is the only usable id. X-Plane offers 63 slots, which caps the traffic Spyglass can see. |
| X3 | PC, 2026-12-14 | Yes. While EZY41PR flew, its position changed on every one of 4375 frames (about 71 fps), so xPilot moves its aircraft every frame, not in steps between network updates. |
| X4 | PC, 2026-12-14 | Changing the view takes the camera back, and the plugin hears it (`[XPS-LOST]`). Taking it again works. `take` from the tower view holds the tower (51.154355, −0.183988, 106.1 m at Gatwick) once it reads the current view each time; the first build reused the first position taken. A misspelt callsign (EZY41PY) logs `[XPS-NOTFOUND]` and holds the aim. |
| X5 | PC, 2026-12-14 | The Mac-built plugin loads in X-Plane 12.4.1, finds all its datarefs (64 TCAS slots), listens on UDP and takes the camera. **Developer → Reload Plugins doesn't load a changed file**: X-Plane kept running the renamed copy, so each update needs an X-Plane restart. |
| X6 | PC, 2026-12-14 | While the plugin holds the camera, X-Plane's zoom keys still fire `sim/general/zoom_in` and `zoom_out`, and the plugin can apply them (zoom 0.6–20 logged). The factor is applied on every frame the command continues, so a held key zooms about 8× a second: too fast for real use. The mouse wheel is untested: it didn't come through over Parsec. |

## VATSIM Radar

Can a browser extension tell which aircraft is selected? The spike read the open
pilot panel and logged each change.

First checked on the Mac, 2026-12-14, by injecting the extension's script into the live
site (VATSIM Radar 2.0.5-4) rather than loading it as an extension:

| # | Run | Finding |
|---|---|---|
| R1 | opened with `?pilot=<CID>`, then clicked BAW771D | The address stays `?pilot=<CID>`: it only names the aircraft the page opened with. |
| R2 | BAW771D open → closed → BAW771C reopened from its tab | `BAW771D`, `none`, `BAW771C`: one line per change. Closing logs `none` only once the panel's closing animation ends, under a second. |
| R3 | BAW771C open for 8 s while its data updated | No repeated lines. |
| R4 | BAW771C open, then BAW771D clicked on the map | One line, `BAW771D`, with no `none` between: switching aircraft doesn't pass through "nothing selected". |
| R5 | loaded unpacked in Brave on the PC, 2026-12-14 | Works as an extension: the badge followed the selected aircraft reliably. |

Never run: what an airport or controller panel reads as.
