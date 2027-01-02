# Architecture decision records

One file per significant decision, numbered sequentially.

- **Status: Accepted**: the body is immutable. A later change supersedes it
  with a new ADR (which says so in its own body) rather than editing this one;
  only the `Status`/`Superseded-by` line here is updated.
- **Status: Proposed**: still a draft; edit it in place.

Right-sized: not every change needs one. A one-line fix doesn't; a decision
that shapes the toolchain, the wire contract, or the codebase's structure does.

| # | Decision | Status |
|---|---|---|
| [0001](0001-camera-strategy.md) | Drive the MSFS 2024 camera with computed rotation | Accepted; rule 5 superseded by [0008](0008-cpp-core-and-rig.md), rule 6's `CAMERA_API` clause by [0010](0010-camera-rejection-interrupts.md); the spike staying in the repository by [0017](0017-public-repository.md) (proposed) |
| [0002](0002-plugin-companion-link.md) | Link the plugin and companion with versioned JSON over loopback UDP | Accepted; rule 3's CI clause superseded by [0004](0004-local-checks.md), its C# output by [0008](0008-cpp-core-and-rig.md); the message table and rule 7, for the EuroScope plugin, by [0013](0013-euroscope-request-link.md) (proposed) |
| [0003](0003-structure-and-toolchain.md) | Structure the companion as ports and adapters, built from the Mac with Windows CI | Accepted; rule 12 superseded by [0004](0004-local-checks.md); rule 8 by [0017](0017-public-repository.md) (proposed); rules 1–5, 9's C# output, 10, 11 and the layout by [0008](0008-cpp-core-and-rig.md) |
| [0004](0004-local-checks.md) | Check every pull request locally, not with GitHub Actions | Accepted; rule 2's .NET steps for Spyglass superseded by [0008](0008-cpp-core-and-rig.md); rule 1 by [0019](0019-actions-publish.md) (proposed) |
| [0005](0005-target-sources.md) | Take the target's callsign from any source and follow it in the sim | Accepted; rule 5 superseded by [0009](0009-source-gone-clears-own-target.md); rule 6's reader for each site, rule 8's pairing token and port, rule 9's message names, and rule 10, by [0014](0014-browser-link.md) (proposed) |
| [0006](0006-name-spyglass.md) | Name the companion app Spyglass | Accepted; rule 2's project names superseded by [0008](0008-cpp-core-and-rig.md); the repository's name by [0017](0017-public-repository.md) (proposed) |
| [0007](0007-console-front-end.md) | Give Spyglass a console front end before the tray | Accepted; rule 1's tray as the next front end superseded by [0021](0021-app-window.md) (proposed) |
| [0008](0008-cpp-core-and-rig.md) | Write Spyglass in C++, with a per-frame rig shared by the app and the X-Plane plugin | Accepted; rule 4's use of SimConnect's C API superseded by [0018](0018-own-msfs-client.md) (proposed) |
| [0009](0009-source-gone-clears-own-target.md) | A source that goes away clears only the target it chose | Accepted |
| [0010](0010-camera-rejection-interrupts.md) | A camera rejection interrupts the camera; only a status change loses it | Accepted |
| [0011](0011-xplane-intent-link.md) | The X-Plane intent link sends snapshots, with an acquire id | Proposed |
| [0012](0012-key-presses-as-counts.md) | The sims report look and zoom key presses as counts; the app applies them | Proposed |
| [0013](0013-euroscope-request-link.md) | The EuroScope plugin sends requests by id; the app answers with status | Proposed |
| [0014](0014-browser-link.md) | The browser extension sends its selection over a loopback WebSocket, checked by origin, from websites the user configures, and has a menu for the camera | Proposed |
| [0015](0015-label-overlay.md) | Draw the labels in the sim's own picture, or in Spyglass's own window over it | Proposed |
| [0016](0016-installer.md) | A native installer for each of Windows, Mac and Linux, that asks which parts to install | Proposed |
| [0017](0017-public-repository.md) | Publish Spyglass from a new repository, without the EuroScope and MSFS SDK files | Proposed |
| [0018](0018-own-msfs-client.md) | Talk to MSFS with our own client, under the LGPL, in place of SimConnect.dll | Proposed |
| [0019](0019-actions-publish.md) | GitHub Actions publishes; pull requests are still checked locally | Proposed |
| [0020](0020-shared-views.md) | Share saved views as zip files, checked in memory and merged without changing the user's own | Proposed |
| [0021](0021-app-window.md) | Spyglass's window is a web page inside the app, and the terminal stays behind a switch | Proposed |
| [0022](0022-stream-deck.md) | A Stream Deck plugin drives Spyglass over its own loopback WebSocket, and also runs on SOOMFON's keys | Proposed |
| [0023](0023-follow-voice.md) | Follow whichever aircraft is transmitting, from TrackAudio or RDF | Proposed |
| [0025](0025-chaseplane.md) | Turn ChasePlane off while Spyglass has MSFS's camera | Proposed |
