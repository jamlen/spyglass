# 0022: A Stream Deck plugin drives Spyglass over its own loopback WebSocket, and also runs on SOOMFON's keys

- Status: Proposed
- Date: 2026-12-30
- Supplements: ADR 0014 (its WebSocket), ADR 0015 (its other aircraft)

## Context

A Stream Deck has keys that show pictures, so it can both control Spyglass and
show what it is doing. A profile of hotkeys can't: Spyglass has no hotkeys, and
the keys couldn't show the aircraft nearby.

Elgato's software runs a plugin as a Node.js program, and speaks JSON to it over
a WebSocket. Mirabox's Stream Dock, and the software other makers have from
Mirabox, such as SOOMFON's, copied those messages and most of the manifest. It
has Node.js 20, no profiles that a plugin can bring, and doesn't run Elgato's
SDK for Node.js.

A plugin may only switch to profiles it brings itself, and a profile is for one
model of Stream Deck.

## Decision

1. **One plugin, in `streamdeck/`, built twice**: for Elgato's software and for
   Mirabox's. The only differences are the manifest, the port, and that the
   second has no profiles and no dials.
2. **Two more WebSockets on loopback**, `127.0.0.1:52704` for Stream Deck and
   `52705` for Stream Dock, as one of each can be used at once. Each works as the
   browser's does (ADR 0014 rule 1), and accepts only the origin
   `streamdeck://app.simspyglass.spyglass`. No web page can send that; another
   program on the PC can, as with the EuroScope and X-Plane links.
3. **The plugin speaks to the software itself**, without Elgato's SDK, as that
   runs on only one of the two.
4. **The plugin sends what was pressed; Spyglass sends what is so.** A
   `deckRequest` carries one console command, or presses of look and zoom, or
   neither, to say that the plugin is there. It goes once, and at least once a
   second; after 3 s without one, the plugin counts as gone, and what it chose
   stays. Spyglass runs the command as if typed, but refuses `quit`, and saves a
   view that the key only numbered, `view-<n>`, under a name for where the camera
   is, if it can tell (jamlen, 2-Jan). The runways are OurAirports' (public
   domain). No list of towers is free of conditions, so a tower is told by its
   height. It answers
   with `deckStatus` on a change, at most ten times a second, and each second.
   The keys show only that status, never what was pressed.
5. **Views and Nearby are drawn over Spyglass's own keys**, so they work in
   the user's own profiles. Where those are less than half the deck, such as one
   folder on a page of its own (jamlen, 31-Dec), they open on a second profile,
   all tiles, as a plugin can draw only on its own keys and switch only to its
   own profiles. A choice or Back returns to the user's. Stream Deck asks to
   install it when first needed. Mirabox's software has no such profiles, and a
   pedal too few keys: there, a page needs four of Spyglass's keys.
6. **Keys offer another airport's views only inside its folder** (jamlen,
   30-Dec: a view elsewhere takes the camera away by mistake). The current
   airport is the one whose saved views the camera is near, not the one last
   named in a command, which can be elsewhere.
7. **Nearby aircraft are asked of the sim only while a key or dial shows
   them**: within 10 NM in any direction, the nearest to the camera first
   (jamlen, 30-Dec). Those on stand are in a folder, as they took the keys from
   the ones on the move (jamlen, 31-Dec), and are the first left out where there
   isn't room for all. The user's own keys follow that order as it changes. The
   page of them all keeps the order it opened in, so that a key can't move under
   a finger. A folder can hold only callsigns with a given start, such as `VCP`
   (jamlen, 31-Dec). Those on stand are in it with the others, as they are few.
   The plugin picks them out of the same 60, so the sims are asked nothing new.
   Each says if it is on stand, taxiing, departing, on approach or flying otherwise, in a
   colour of its own (jamlen, 30-Dec). One on the ground is taxiing if it has
   moved in the last 5 minutes, as in ADR 0015 rule 9, so that it isn't on stand
   at a holding point; Spyglass doesn't know where the stands are. Nor the
   runways: one faster than 30 kt on the ground is departing (jamlen, 30-Dec), or
   still on approach if it has just landed. In X-Plane
   its height comes from a probe of the terrain, as XPMP2, the library most
   VATSIM traffic comes through, doesn't fill `weight_on_wheels`. No sim says
   which aircraft are on approach: it is one that comes down below 4,000 ft above
   the ground, until it climbs, or lands and slows down. The followed aircraft
   says it at any distance (jamlen, 30-Dec).
8. **A ready-made profile for each Stream Deck** whose model number is known:
   the 15-key ones, Mini, XL, Mobile, Pedal, +, Neo and + XL. Elgato doesn't
   document the file, so it is made to match what its app exports.
9. **The software's list has five actions**: Camera, Zoom, Labels, Saved views
   and Aircraft (jamlen, 30-Dec). What a key or dial does is chosen in the
   action's settings, on one page that both makers' software shows. One action
   for each key made a list of 28.
10. **Text on the keys is drawn as outlines** of the website's font, as Stream
    Deck draws an SVG's text only with fonts the PC has.

## Consequences

- The messages are generated from the schemas, so the plugin and Spyglass must
  be from the same release; otherwise the keys stay dim and Spyglass says why.
- On Mirabox's software the user places the keys by hand, once.
- An update of Elgato's app could refuse the profiles. The plugin's keys can
  still be placed by hand.
