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
profile of your own, drag the keys from **Spyglass** in the list of actions.

## SOOMFON and Mirabox

You need version 3.10.188.226 or later of the controller's software, Stream Dock.

1. Close the software, from its icon by the clock too.
2. Download `Spyglass-<version>-stream-dock.zip` from the
   [latest release](https://github.com/jamlen/spyglass/releases/latest) and unzip
   it into `%APPDATA%\HotSpot\StreamDock\plugins`, so that
   `app.simspyglass.spyglass.sdPlugin` is a folder there. On a Mac, it is
   `~/Library/Application Support/HotSpot/StreamDock/plugins`.
3. Start the software, and drag the keys from **Spyglass** in the list of actions.

The software takes no ready-made profile from a plugin. On 15 keys, this is a
good place for each:

| | | | | |
|---|---|---|---|---|
| Camera | Following | Look up | Zoom in | All views |
| All nearby | Look left | Centre | Look right | Auto-zoom |
| Labels | Label style | Look down | Zoom out | New aircraft |

The knobs and the screen beside the keys aren't used.

## The keys

- **Camera** takes the sim's camera, or gives it back.
- **Following** shows the aircraft and how far away it is. Press it for the
  aircraft nearby, or hold it to stop following.
- **All nearby** and **All views** take over all of Spyglass's keys until you
  choose. The followed aircraft has an amber ring; the view you are at is green.
- **Aircraft** within 10 NM say if they are on the ground or on approach. No sim
  gives the second: it means coming down below 4,000 ft above the ground, so an
  aircraft landing at another airport nearby says it too.
- **Views** have a folder for each airport. Outside the folders, the keys only
  offer views at the airport the camera is at.
- **Save view** saves under the next free name, such as `view-7`. To
  remove one, type `position delete EGLL view-7` in Spyglass.
- **Look** and **Zoom** keep going while you hold them.
- **Nearby aircraft** go by distance from the camera, the nearest first. The order
  changes as they move, but not while **All nearby** is open.
- **Saved view** and **Nearby aircraft** can be added several times: each shows the
  next one, and the last opens the rest.

A dim key can't do anything now, mostly because Spyglass doesn't hold the
camera. When Spyglass isn't running, they all are.

## Build it

`npm ci && npm run build` puts both plugins in `dist/`. `npm test` runs the tests.
`glyphs.py` makes the letters again, from the website's font.
