# Security

## Report a problem

Please don't open a public issue. Use
[Report a vulnerability](https://github.com/jamlen/spyglass/security/advisories/new),
which only the maintainer can read. Say which version and system you use, and
how to reproduce it. This is a spare-time project, so a reply can take a few days.

Fixes go into the next release. Only the
[latest release](https://github.com/jamlen/spyglass/releases/latest) is
supported.

## What to expect of Spyglass

- **It listens only on your own computer**, `127.0.0.1`: port 52701 for the
  browser extension, 52702 and 52703 for the X-Plane and EuroScope plugins, and
  52704 and 52705 for the Stream Deck plugins. A connection from another computer is a bug.
- **The browser port accepts only the Spyglass extension**, by its origin
  (ADR 0014).
- **The Stream Deck ports accept no web page**, by the origin (ADR 0022).
- **The X-Plane, EuroScope and Stream Deck links have no password.** Another program on
  the same computer could send them commands, which can move the sim's camera.
- **It downloads VATSIM's public flight plans** for the labels, and sends
  nothing about you.
- **The extension** reads the selected callsign, and only on websites you
  choose ([privacy policy](browser/PRIVACY.md)).

## Check a download

Download only from this repository's
[releases](https://github.com/jamlen/spyglass/releases). The installers aren't
signed, so Windows and macOS warn about them. Compare the file with the
release's `SHA256SUMS.txt`:

- Windows: `Get-FileHash .\Spyglass-<version>-windows-setup.exe`
- Mac: `shasum -a 256 Spyglass-<version>-mac.pkg`
- Linux: `sha256sum Spyglass-<version>-linux.run`
