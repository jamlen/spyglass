# 0008: Write Spyglass in C++, with a per-frame rig shared by the app and the X-Plane plugin

- Status: Accepted
- Date: 2026-12-14
- Supersedes: ADR 0003 rules 1–5, 9 (its C# output), 10 and 11, and its
  `companion/` layout; ADR 0001 rule 5; the C# half of ADR 0002 rule 3; the
  project names in ADR 0006 rule 2; the .NET steps of ADR 0004 rule 2 for
  Spyglass (the frozen C# spike keeps its own)
- Superseded-by: ADR 0018 (rule 4's use of SimConnect's C API)

## Context

ADR 0003 made Spyglass a C# app, with ports and adapters, a `Spyglass.Core`
tested on the Mac, and the EuroScope plugin as the only C++. C# was never
weighed against anything: it came from the camera spike, whose P/Invoke
bindings to SimConnect worked.

Spyglass now has to support X-Plane 12 as well as MSFS 2024. An X-Plane
spike (`spike/xp-plugin`, findings X1–X6, on X-Plane 12.4.1 with xPilot)
found:

- **X-Plane only lets a plugin inside it move the camera.** The plugin hands
  X-Plane a function through `XPLMControlCamera`, and X-Plane calls it every
  frame for the pose.
- **The aim has to be recomputed every frame (X1).** An aircraft taking off
  780 m from Heathrow's tower swung the aim at up to 11.8°/s. Recomputed
  every frame at 60 fps, it moved at most 0.16° per frame. Held and
  recomputed at 30 Hz, the same frames jump up to 0.33°; at 10 Hz, 0.75°.
  At the zoom used (about 8×) those jumps are eight times larger on screen.
  A separate program sending poses would do worse still, because its
  messages don't arrive in step with X-Plane's frames. MSFS showed the same
  (camera spike finding 20: 0.16° every frame against 0.69° at 10 Hz).
- **Traffic carries callsigns (X2) and moves every frame (X3).** xPilot's
  aircraft are TCAS targets whose `flight_id` is the VATSIM callsign, at
  most 7 characters, and whose position changes on every frame.
- **A plugin update needs an X-Plane restart (X5).** Developer → Reload
  Plugins doesn't load a changed file.
- **The plugin can apply X-Plane's zoom commands (X6)** while it holds the
  camera, so zoom stays in the user's hands.
- **A plugin cross-compiled on the Mac works (X5).** clang-cl against an
  `xwin` splat builds a Windows x64 `.xpl` that loads and runs.

So the per-frame camera logic (where the camera is, finding the target by
callsign, aiming, and later the chase and orbit modes) must run inside
X-Plane, in C or C++. With a C# Spyglass that logic would exist twice, in two
languages, for the two sims.

## Decision

### One C++ codebase, split by what runs every frame

```mermaid
flowchart TB
  es["EuroScope plugin<br/>C++ x86, in EuroScope"]
  br["Browser extension"]
  subgraph app["Spyglass app (C++ x64)"]
    src["Target sources<br/>UDP, WebSocket, console"] --> ses["Session<br/>latest target wins"] --> rigA["Rig"]
  end
  subgraph xp["X-Plane 12 process"]
    subgraph xpl["Spyglass plugin (.xpl)"]
      rigX["Rig (same code)"]
    end
  end
  es -- "UDP :52700" --> src
  br -- "WebSocket :52701" --> src
  rigA -- "SimConnect, every frame" --> msfs["MSFS 2024"]
  ses -- "intent, loopback UDP" --> xpl
```

1. **Spyglass is C++20**, built with CMake. The C# `Spyglass.Core` is
   replaced, not ported line by line; the frozen C# spike stays as evidence.
2. **The rig is the per-frame core**: a library with no OS, sim or network
   headers. Each frame it takes the camera intent (position, target
   callsign, mode, zoom), looks the target up, and produces the camera pose.
   It holds the aiming geometry and the camera modes. It reaches the sim
   only through ports: a camera port (take, release, set pose, and the
   "lost the camera" event) and a traffic port (find a callsign, read its
   position).
3. **The session is the rest of the core**, also free of OS and sim
   headers: the target sources and "latest selection wins" (ADR 0005), the
   out-of-range rule, saved views, the ownership rules (ADR 0001 rules 6–8),
   plugin liveness (ADR 0002 rule 7), and the intent it hands to the rig.
4. **The app runs the session, and the rig for MSFS.** The SimConnect
   adapter calls SimConnect's C API directly. It drives the rig on
   SimConnect's frame event, so MSFS also gets every-frame aiming (camera
   spike finding 20), and keeps ADR 0001 rule 4's readback unswap in one
   place.
5. **The X-Plane plugin carries the rig and nothing else of Spyglass.** Its
   adapters are `XPLMControlCamera` for the camera port and the TCAS target
   datarefs for the traffic port. It receives intent from the app over
   loopback UDP whenever the intent changes, and sends back what it is doing
   (holding the camera or not, target found or not, the camera pose). The
   rig aims every frame from the latest intent, so the link's timing never
   reaches the picture. X-Plane taking the camera back, when the user picks
   another view, is a loss like a camera panel revoke under ADR 0001 rule 7:
   the plugin reports it and doesn't take the camera back by itself.
6. **The app ↔ plugin intent link follows ADR 0002's contract rules.** Its
   messages join the JSON Schema in `protocol/schema/`, carry `v`, `type` and
   `seq`, and are parsed into generated types at both ends. The plugin
   listens on `127.0.0.1:52702` (configurable).
7. **The app stays the only composition root** (ADR 0007). The X-Plane
   plugin is a second, separate binary that builds only the rig and its own
   adapters.

### Layout

```
spyglass/
  rig/          the per-frame core (library)
  session/      the rest of the core (library)
  adapters/     simconnect/, link/ (UDP, WebSocket, intent), config/, console/
  app/          the Spyglass executable: the composition root
  xplane/       the X-Plane plugin target, and sdk/ (moved from xplane-plugin/sdk)
  tests/        host tests for rig, session and the portable adapters
plugin/         the EuroScope plugin, as before
protocol/       the JSON Schema and its generator (ADR 0002)
```

### Libraries, all vendored or pinned

8. **JSON:** nlohmann/json, with types generated by quicktype from the
   schema (ADR 0002 rule 3, now C++ on both sides). The app validates
   against the schema itself with json-schema-validator, which is built on
   nlohmann/json.
9. **Tests:** doctest, vendored as a single header.
10. **Logging:** spdlog, writing a rolling file with a distinct event id for
    every error path (ADR 0003 rule 5's intent, in C++).
11. **The WebSocket server** for the browser source (ADR 0005) is chosen when
    that source is built.

### Builds and checks

12. **Everything builds from the Mac.**
    - Host builds run the rig, session and portable adapter tests, with
      AddressSanitizer and UndefinedBehaviorSanitizer.
    - The Windows x64 app and `.xpl`, and the x86 EuroScope plugin, are
      cross-compiled with clang-cl against an `xwin` splat, as the spikes do.
    - Warnings are errors, and `clang-format --dry-run --Werror` checks
      formatting.
    - The Mac and Linux `.xpl` builds are added when someone runs X-Plane
      there.
13. **`scripts/check.sh` runs all of that** in place of the Spyglass .NET
    steps (ADR 0004 rule 2). The MSVC reference build moves into
    `check-windows.ps1` for the app and the `.xpl` as well as the EuroScope
    plugin.

## Alternatives rejected

- **Keep C#, and write the X-Plane per-frame logic again in C++.** The
  camera modes would exist twice, in two languages, kept in step by hand.
  Shared test vectors would only partly guard that.
- **Keep C#, and send X-Plane a pose from the app every so often.** X1 rules
  this out: held aims visibly step when zoomed, and loopback messages
  arrive out of step with X-Plane's frames.
- **All of Spyglass inside the X-Plane plugin, for X-Plane users.** It saves
  a process, but every change to the sources, the WebSocket server or the
  config would then need an X-Plane restart (X5), and the browser's
  WebSocket server would run inside the sim.
- **Rust.** A single native binary and good cross-compiling, but SimConnect
  is a C API and its Camera API is new enough that no crate covers it, so
  the bindings would be written by hand anyway. The X-Plane and EuroScope
  SDKs are C and C++, and the EuroScope plugin must be an MSVC-ABI C++
  class. C++ is the one language every integration speaks natively.

## Consequences

- **The C# `Spyglass.Core` (geometry and the ownership state machine) is
  rewritten in C++**, test first, from its existing tests. Issue #15 (menus
  interrupt rather than lose the camera) lands in the C++ session.
- **A rig change means restarting X-Plane** to load the new `.xpl`. Keeping
  the session in the app keeps those changes rare.
- **X-Plane sees at most 63 aircraft**, the TCAS slots, and callsigns longer
  than 7 characters are cut short in `flight_id`. Following by callsign
  matches on the first 7 characters there.
- **The rig works in two frames of reference**: X-Plane's local metres and
  MSFS's latitude, longitude and altitude. The rig's geometry covers both,
  tested on the Mac.
- **SimConnect's header and library come from the MSFS SDK.** Whether they
  can be committed, and whether `SimConnect.dll` can be shipped, is still
  open, and is decided when the SimConnect adapter is built.
- **The tray** is Win32 first. A Mac or Linux tray comes with those X-Plane
  builds.
- **What's lost:** .NET's built-in WebSocket server, JSON Schema validation,
  logging and WinForms are replaced by the libraries above or by our own
  code, and C++ needs the sanitizers and strict warnings to keep memory
  errors out.
