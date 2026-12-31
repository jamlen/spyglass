# 0024: Phones and tablets open Spyglass's page over the home network, once paired with a code

- Status: Proposed
- Date: 2026-12-31
- Supplements: ADR 0021 (its rule 10 asks for this record)

## Context

The user wants Spyglass's window on a phone or tablet too, as a second screen
for the Spyglass on the PC, and has approved its design on the mock-up.

- Until now nothing in Spyglass listens beyond the PC itself.
- Whoever reaches the page can move the camera, and sees the callsigns near it.
- The page is one file that doesn't know what shows it (ADR 0021 rule 5).
- A browser shows a plain `http://` page from a home address, without
  `https://`'s protections. A certificate it would trust needs a public name
  for a private address, or a warning to click through on every device.
- Any website open on the same network can ask a browser to send requests to a
  home address, and a hostile one can point its own name there (DNS rebinding).

## Decision

1. **`phone on` has Spyglass listen on TCP port 52706 on the home network, and
   `phone off` stops it.** It is off to start with, and Spyglass remembers which.
   The window has the same under Phone, at its top. From EuroScope it can't be
   used, as its answers hold the code.
2. **The device opens `http://<the PC's address>:52706` in its browser.** There
   is no app to install. The window shows the address as a QR code too, with
   the pairing code in it, so a phone's camera is enough.
3. **Each device is paired once, with a code of six digits** that Spyglass shows
   on the PC when `phone on` or `phone` is typed, or a button is pressed in the
   window. A code works for one device, for ten minutes, and is void after five
   wrong tries.
4. **A paired device keeps a key of 128 random bits**, in its browser's storage,
   and sends it each time it connects. Spyglass keeps only the keys' hashes, in
   `phone.txt`. `phone forget` makes every device pair again.
5. **Only the home network is answered.** Spyglass drops a connection from an
   address that isn't a private one (RFC 1918, link-local, or 100.64.0.0/10, as
   Tailscale uses), so a router that forwards the port by mistake doesn't open
   it to the internet. It answers only a request whose `Host` is a number, not
   a name, and takes a WebSocket only from a page it served itself (`Origin`).
6. **It is plain HTTP, and the help says what that means:** someone on the same
   network who can read its traffic could copy a key, and then move the camera
   and see what the page shows. They reach nothing else on the PC. So it is for
   a network the user trusts.
7. **A device gets the same messages as the window**, `uiState`, `uiLog` and
   `uiRequest`, as text over a WebSocket. Several can be connected at once.
   What Spyglass takes from one is less: not `quit`, `ui`, `phone`, or
   importing and exporting views, which stay on the PC. The state it sends a
   device leaves out the address and code.
   - The first message is `phoneHello`, with the code or the key, and the answer
     `phoneWelcome`, with a new key or why not. Until then nothing else is sent.
   - Colours, and whether the map is hidden, are each device's own. The map's
     ranges are shared with the window.
   - Spyglass sends the state again every five seconds, so a page that hears
     nothing for twelve knows that it has lost Spyglass, says so, and keeps
     trying. A page from before Spyglass was restarted loads itself again.
8. **A narrow screen gets the phone's layout:** the camera on top, and tabs below
   for the map, the aircraft, the views and the settings, with the log. A tablet
   gets the window's.
9. **It has a thread of its own.** The camera's loop only leaves and picks up
   messages, as with the window (ADR 0021 rule 6). While no device is connected
   it costs next to nothing, and Spyglass asks the sim for nothing more.

## Alternatives rejected

- **HTTPS with a certificate of our own.** Every device would show a warning to
  click through, or have to install the certificate.
- **A server on the internet between them.** It would cost money, need an
  account, and stop working when we do. Spyglass sends nothing to one today.
- **No pairing.** A guest, or anything else on the network, could move the
  camera.
- **Apps for iPad and Android.** Two stores and two more builds, to show the
  same page.
- **A name such as `spyglass.local`.** Android's browsers and some networks
  don't find it, and rule 5 would lose its check on the `Host`.

## Consequences

- The first time, Windows asks whether Spyglass may use the network, and the
  user has to allow private networks. The question can be behind the sim, and
  if it was refused, or the network is marked public, a phone just waits. The
  window and the help say so. A program moved elsewhere is asked about again.
- The PC's address can change, and with it a device's stored key is out of
  reach, as browsers keep it by address. Pairing again takes a few seconds, and
  a router can be told to keep the address.
- A browser lets the screen sleep on such a page, and stops it while asleep. It
  connects again once it is looked at.
- Building Spyglass for Linux now needs Node too, for the page.
