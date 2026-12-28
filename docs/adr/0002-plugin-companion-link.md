# 0002: Link the plugin and companion with versioned JSON over loopback UDP

- Status: Accepted
- Date: 2026-12-13
- Superseded-by: ADR 0004 (the CI clause of rule 3); ADR 0008 (rule 3's C# output)

## Context

The EuroScope plugin (C++, x86 DLL) and the companion (C#, x64) run on the
same Windows PC. The plugin sends the selected target and the user's
commands; the companion streams back the camera state for the plugin to
draw. Either side can start, stop or restart at any time: the plugin may
launch the companion, EuroScope may unload the plugin, and the companion
must sit idle and retry while either the plugin or the sim is missing.

The contract crosses a language boundary, so it must be defined once and
never copied by hand on each side, and each side must validate what it
receives before using it.

This ADR covers the transport and the message contract only. How the plugin
launches and stops the companion is left to a later ADR.

## Decision

### Transport

1. **UDP on loopback.** The companion binds `127.0.0.1:52700`. The plugin
   sends from an ephemeral port, and the companion replies to the address of
   the last valid message it received. Both ports are configurable. Each
   side ignores datagrams from anything other than `127.0.0.1`.
2. **One message per datagram**, at most 8 KiB. A datagram is a complete
   message, so there is no framing, and there is no connection for a
   restart to break.

### Encoding and contract

3. **UTF-8 JSON, defined once as JSON Schema** in `protocol/schema/`. The C#
   and C++ types are generated from the schema with quicktype (C#:
   System.Text.Json; C++: nlohmann/json, header-only), and the generated
   files are committed so neither build needs Node. CI regenerates them and
   fails on any difference. Nobody edits generated files.
4. **Parse at the boundary.** Each side parses a datagram with the generated
   types and drops it, with a logged error id, if it doesn't parse or fails
   the schema's constraints. The companion also validates against the schema
   itself, since it can do so cheaply.
5. **Every message carries `v` (protocol major), `type` and `seq`.** A
   receiver drops messages whose `v` differs from its own and reports a
   version mismatch, which the plugin shows on screen. Within a major,
   changes are additive only: receivers ignore unknown fields, and new
   fields are optional.

### Messages (v = 1)

| Direction | Type | Rate | Content |
|---|---|---|---|
| plugin → companion | `heartbeat` | after 2 s without any other plugin message | plugin version |
| plugin → companion | `target` | on each radar update, and when the selection changes | callsign, latitude, longitude, altitude (ft), ground speed (kt), track (°), timestamp; or "none" |
| plugin → companion | `command` | on user action | `acquire`, `release`, `setMode` (spotter, chase or orbit, plus vantage point id), `captureVantage` (name) |
| companion → plugin | `state` | 10 Hz | camera latitude, longitude, altitude (m), heading, pitch down, FOV; ownership (`acquired`, `notAcquired`, `userDisabled`, `acquiredByOther`, `simDisconnected`); mode; target callsign; last applied command `seq` |
| companion → plugin | `vantages` | on change, and on the first message from a new plugin address | the airport's vantage points |

6. **State is a snapshot; commands are acknowledged.** A lost `state` or
   `target` is replaced by the next one. A `command` is resent every 500 ms
   until a `state` reports its `seq` as applied, and is abandoned after 5 s
   with an error the user can see.
7. **Liveness.** Any valid plugin message (`heartbeat`, `target` or
   `command`) proves the plugin is alive; `heartbeat` exists only to fill
   gaps when the plugin has nothing else to send. The companion treats the
   plugin as gone after 6 s without any plugin message, which tolerates two
   missed heartbeats, and releases the camera (ADR 0001, rule 8). That 6 s
   is the longest the user can be left in the add-on camera if EuroScope
   hangs or crashes, since the view keys can't take it back (ADR 0001, F11).
   The plugin treats the companion as gone after 3 s without `state`, and
   shows that on the radar screen.

## Alternatives rejected

- **Named pipes.** Reliable and ordered, but stream-based (needs framing)
  and connection-based (needs reconnect logic on both sides for every
  restart). Loopback UDP gives message boundaries and restart tolerance for
  free; loss on loopback is negligible, and rule 6 covers what can't be lost.
- **FlatBuffers.** Single-sourced schema, generated code for both languages,
  a verifier, and a small header-only C++ runtime, so it meets the contract
  rule as well as JSON Schema does. Rejected for readability: JSON messages
  can be read in logs, captured with any UDP tool, and written by hand to
  test the companion without EuroScope. At these sizes and rates, compactness
  doesn't matter.
- **Hand-written JSON on both sides with shared test fixtures.** Simplest,
  but it duplicates the contract by hand in two languages, which fixtures
  only partly guard.
- **A fixed binary struct.** It would need the layout written twice (C++
  and C#) and gives no versioning story.

## Consequences

- `protocol/` holds the schema and a script that runs quicktype. Both the Mac
  and CI need Node for regeneration only.
- EuroScope reports target positions at the radar update rate, which is
  seconds apart, while the camera updates at 10 Hz. The companion must
  extrapolate the target from ground speed and track between updates. That
  belongs in the companion's domain and is tested there.
- Because `target` carries the callsign, the companion could later aim at
  the matching aircraft in the sim (via SimConnect AI objects) instead of
  the extrapolated position. That is a separate decision.
- A small test sender, a CLI tool that sends `heartbeat`, `target` and
  `command` messages, can drive the companion on the PC before the plugin
  exists.
