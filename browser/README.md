# Spyglass browser extension

Select an aircraft on [vatsim-radar.com](https://vatsim-radar.com), or on
another website you add, and Spyglass's camera follows it (ADR 0014).
For Chrome, Brave and other Chromium browsers, version 120 or later, on the PC
that runs Spyglass.

## Load it

1. Download `Spyglass-<version>-chrome-extension.zip` from the
   [latest release](https://github.com/jamlen/spyglass/releases/latest) and unzip
   it. Or build it with `npm ci && npm run build`, which puts it in `dist/`.
2. Open `chrome://extensions` (or `brave://extensions`) and turn on
   **Developer mode**.
3. Click **Load unpacked** and choose the folder.
4. Pin Spyglass to the toolbar, so its badge shows.

To update it, replace the folder's files and click the reload icon on the
extension's card. Keep the folder where it is: Chrome runs the extension from it.

## Use it

Click the toolbar button to open its menu. Spyglass must be running for all but
the first of these:

- **Tracking**: follow the aircraft you select on the websites. It starts off each
  time the browser starts, and the camera must be held to follow anything.
- **Camera**: take the sim's camera (**Acquire**) or give it back (**Release**).
- **Position**: move the camera to a saved position, or save the current one under
  an airport and a name. The airport the camera is at comes first in the list, then
  the others, nearest first. **Replace** says that the name is taken, and saves over it.
- **Auto-zoom** and **Labels**: as `autozoom` and `labels` in Spyglass's console.

The menu shows what Spyglass is doing now, also when you change it in EuroScope or
the console.

| Badge | Meaning |
|---|---|
| none | Off: clicks on the website change nothing. |
| `on`, amber | On, but the camera isn't following the aircraft. Hover, or open the menu, to see why. |
| `TRK`, green | The camera is following the aircraft you selected. |

Closing the aircraft's panel, its tab or the browser stops following it.
Spyglass follows whichever was chosen last: here, in EuroScope or in its console.

While tracking is on, VATSIM Radar's map also shows the camera, with a dotted line
to the aircraft it follows, and your saved positions once you zoom in: the one the
camera is at is green. Other websites' maps don't show them.

## Websites

Choose **Websites and settings** in the menu to add a website, change
one, or switch one off. For each you give:

- **Address**: its https address. `*.example.com` covers every subdomain.
- **Aircraft panel**: a CSS selector for the panel that is there only while an
  aircraft is selected.
- **Callsign**: a CSS selector for the callsign inside that panel.
- **Pick out the callsign**, if that text holds more: a regular expression whose
  first group is the callsign. For `British Airways 31 (BAW31A)`, `\((\w+)\)`.

To find a selector, right-click the panel on the website and choose **Inspect**.
Prefer a class whose name says what it is over one that looks random, which
changes with each release of the site. Chrome asks you to allow each website you
add.

The list shows what each website's open page reads as now, so you can check a
site you added by selecting an aircraft on it. "A panel is open, but there's no
callsign where it should be" means a selector doesn't fit, or the website has
changed. For VATSIM Radar, **Edit** lets you correct it, and **Reset to default**
puts it back.

## Develop

`npm run typecheck` and `npm test` check it; `scripts/check.sh` runs both. The
message types come from `protocol/generate.sh`.

Spyglass accepts connections only from the ids in `app/src/web_socket_server.h`. The
`key` in `static/manifest.json` fixes the one for a copy loaded by hand, so changing
one means changing the other. The Chrome Web Store gives its copy the other id, and
is sent the extension without the `key`.

The icons are the app's, "Through the lens": `static/icons/16.png` is drawn from its
small version, with heavier lines, and the rest from the full one.
