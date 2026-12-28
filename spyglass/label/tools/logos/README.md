# Airline logos for the label

Spyglass's label shows an airline's logo when it has one, and its name
otherwise. No logos come with Spyglass: they are the airlines' trademarks.
This script makes a set of about 230 on your own PC, from
[Soaring Symbols](https://github.com/soaring-symbols/soaring-symbols). Read
its [disclaimer](https://github.com/soaring-symbols/soaring-symbols/blob/main/DISCLAIMER.md)
first; the logos are for your own use, not to commit, upload or pass on.

You need [Node.js](https://nodejs.org) 20.6 or later, and this folder on your PC:
download **Source code (zip)** from the
[latest release](https://github.com/jamlen/spyglass/releases/latest) and unzip
it. In a Command Prompt, in its `spyglass\label\tools\logos` folder:

```
npm ci
node logos.js "%LOCALAPPDATA%\Spyglass\logos"
```

For the label in MSFS's own picture, then close MSFS and run Spyglass's
installer again with **MSFS 2024 label panel** ticked, as the panel keeps its own
copy.

You can also add logos of your own: a PNG named by the airline's three-letter
ICAO code, such as `BAW.png`.
