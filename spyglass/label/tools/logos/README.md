# Airline logos for the label

Spyglass's label shows an airline's logo when it has one, and its name
otherwise. No logos come with Spyglass: they are the airlines' trademarks.
This script makes a set of about 230 on your own PC, from
[Soaring Symbols](https://github.com/soaring-symbols/soaring-symbols). Read
its [disclaimer](https://github.com/soaring-symbols/soaring-symbols/blob/main/DISCLAIMER.md)
first; the logos are for your own use, not to commit, upload or pass on.

You need [Node.js](https://nodejs.org) 20.6 or later. In a Command Prompt, in
this folder:

```
npm ci
node logos.js "%LOCALAPPDATA%\Spyglass\logos"
```

For the label in MSFS's own picture, then close MSFS and install the label
panel again, as it keeps its own copy.

You can also add logos of your own: a PNG named by the airline's three-letter
ICAO code, such as `BAW.png`.
