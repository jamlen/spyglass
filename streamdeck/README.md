# Spyglass for Stream Deck

Keys that show what Spyglass is doing and control it: the aircraft near you, your
saved views, look, zoom and labels (ADR 0022). For Elgato's Stream Decks, and
for SOOMFON's and Mirabox's 15-key controllers. It works on the PC or Mac that
runs Spyglass, with the Spyglass it came with.

## Elgato Stream Deck

You need Stream Deck 7.1 or later. Download `Spyglass-<version>.streamDeckPlugin`
from the [latest release](https://github.com/jamlen/spyglass/releases/latest) and
double-click it. It brings a profile named Spyglass for your model: the 15-key
Stream Decks, Mini, Neo, XL, +, + XL, Pedal and Mobile. On another model, or in a
profile of your own, drag an action from **Spyglass** in the list onto a key or
dial, and choose what it does in the settings below.

## SOOMFON and Mirabox

You need version 3.10.188.226 or later of the controller's software, Stream Dock.

1. Close the software, from its icon by the clock too.
2. Download `Spyglass-<version>-stream-dock.zip` from the
   [latest release](https://github.com/jamlen/spyglass/releases/latest) and unzip
   it into `%APPDATA%\HotSpot\StreamDock\plugins`, so that
   `app.simspyglass.spyglass.sdPlugin` is a folder there. On a Mac, it is
   `~/Library/Application Support/HotSpot/StreamDock/plugins`.
3. Start the software, drag an action from **Spyglass** in the list onto a key, and
   choose what it does in the settings below.

The software takes no ready-made profile from a plugin. On 15 keys, this is a
good place for each, by action and setting:

| | | | | |
|---|---|---|---|---|
| Camera: Take or give back | Aircraft: Following | Camera: Look up | Zoom: In | Saved views: All views |
| Aircraft: All nearby | Camera: Look left | Camera: Centre | Camera: Look right | Zoom: Auto-zoom |
| Labels: Which aircraft | Labels: Style | Camera: Look down | Zoom: Out | Camera: New aircraft |

The knobs and the screen beside the keys aren't used.

## The keys

There are five actions, and each can do several things:

| Action | On a key | On a dial |
|---|---|---|
| **Camera** | Take or give back, look left, right, up or down, centre, new aircraft | Look round, look up and down |
| **Zoom** | In, out, auto-zoom | Zoom |
| **Labels** | Which aircraft, style, colour | Which aircraft |
| **Saved views** | One view, all views, next view, save view | Pick a view |
| **Aircraft** | One nearby, following, all nearby, all nearby by callsign, next nearby, stop following | Pick an aircraft |

- **Take or give back** takes the sim's camera, or gives it back.
- **Following** shows the aircraft, where it is in its flight and how far away it is,
  at any distance. Press it for the
  aircraft nearby, or hold it to stop following.
- **All nearby** and **All views** take over all of Spyglass's keys until you
  choose. The followed aircraft has an amber ring; the view you are at is green.
- **Aircraft** within 10 NM say where they are in their flight: grey is on stand,
  green taxiing, violet departing, pink on approach and blue flying otherwise. Spyglass works this
  out from how they move. One that has stood still for 5 minutes is on stand.
  One faster than 30 knots on the ground is departing, unless it has just landed.
  One coming down below 4,000 ft above the ground is on approach, even to
  another airport nearby.
- **Views** have a folder for each airport. Outside the folders, the keys only
  offer views at the airport the camera is at.
- **Save view** names the view by where the camera is: `27l-threshold`,
  `27l-runway` beside that half of the runway, `27l-approach` up to 5 km out, or
  `tower` if it is 20 m to 150 m above the airport and not at a runway. Another from the same place is
  `tower-2`. Anywhere else, it is the next free number, such as `view-7`. To
  remove one, type `position delete EGLL view-7` in Spyglass.
- **Auto-zoom** goes back and forth: off, wide, spotter, wide, off.
- Looking and zooming keep going while you hold them.
- **Aircraft on stand** are in a folder of their own, **On stand**. The last
  **One nearby** key opens it, and it is the first key of **All nearby**. Next
  nearby and the dial pass over them.
- **One nearby** goes by distance from the camera, the nearest first. The order
  changes as they move, but not while **All nearby** is open.
- **All nearby, by callsign** is a folder of only the aircraft whose callsign
  starts with what you type in its settings, such as `VCP` for one airline or
  `BAW12` for a flight. Type several with commas between, such as `VCP, BAW`.
  Those on stand are in it too, after the ones on the move. In a multi-action it
  follows the nearest.
- **Folders** open over Spyglass's own keys. If those are less than half the
  deck, they open on a profile named Spyglass tiles instead, and return to yours
  once you choose. Stream Deck asks to install it the first time. SOOMFON's and
  Mirabox's software can't do that, so a page there needs at least four of
  Spyglass's keys.
- **One view** and **One nearby** can be added several times: each shows the
  next one, and the last opens the rest.

A dim key can't do anything now, mostly because Spyglass doesn't hold the
camera. When Spyglass isn't running, they all are.

## Build it

`npm ci && npm run build` puts both plugins in `dist/`. `npm test` runs the tests.
`glyphs.py` makes the letters again, from the website's font.
