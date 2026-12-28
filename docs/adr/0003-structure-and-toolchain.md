# 0003: Structure the companion as ports and adapters, built from the Mac with Windows CI

- Status: Accepted
- Date: 2026-12-13
- Superseded-by: ADR 0004 (rule 12 and its CI mentions); ADR 0017 (rule 8); ADR 0008 (rules 1–5, 9's C# output, 10, 11 and the `companion/` layout)

## Context

ADR 0001 fixes how the camera is driven, and ADR 0002 fixes the contract
between the plugin and the companion. Before writing either side, the
repository needs a shape: where each part lives, how the companion's logic
is kept testable away from Windows, how both are built, and what CI checks.

Day-to-day development happens on an Apple Silicon Mac. MSFS, EuroScope and
SimConnect only run on the Windows PC, where every run so far has been done
by hand. So the more logic that can be built and tested on the Mac, the
fewer round trips to the PC.

The plugin has constraints of its own. EuroScope loads plugins as 32-bit
(x86) DLLs built with the MSVC C++ ABI: its `EuroScopePlugInDll.lib` uses
MSVC name mangling, and the loader looks for MSVC-style exports.

How the plugin launches and stops the companion stays out of scope, as in
ADR 0002.

## Decision

### Repository layout

```
companion/   C# companion: solution, src/, tests/
plugin/      C++ EuroScope plugin: CMake, src/, tests/, sdk/, cmake/
protocol/    JSON Schema (ADR 0002) and the generator script
spike/       the camera API spike, frozen as evidence (ADR 0001)
docs/adr/
```

### Companion: ports and adapters

1. **`Companion.Core`** (`net10.0`, no Windows or SimConnect dependency)
   holds the domain and the application logic, and declares the ports:
   - the aiming geometry (from the spike's `GeoMath`), and target
     extrapolation between radar updates (ADR 0002, Consequences);
   - the camera modes (spotter, chase, orbit) as functions from target and
     settings to a camera pose;
   - the ownership state machine of ADR 0001, rules 6–8, and the plugin
     liveness rules of ADR 0002, rule 7;
   - a tick loop that, at each tick, turns the latest inputs into at most one
     camera command;
   - ports: `ISimCamera` (acquire, release, set pose, status and exception
     events), `IPluginLink` (inbound target, commands and liveness; outbound
     state and vantages), `IVantageStore`, `IClock`, and `IUserNotice` (what
     the tray shows).
2. **Adapters**, one project per external dependency:
   - `Companion.SimConnect`: native SimConnect through P/Invoke (from the
     spike's `Native.cs`, ADR 0001 rule 5), including the readback unswap
     (rule 4);
   - `Companion.Link`: loopback UDP and the generated protocol types
     (ADR 0002);
   - `Companion.Config`: the per-airport vantage point JSON files.
3. **`Companion.App`** (`net10.0-windows`, WinForms tray icon) is the only
   composition root: it builds the adapters, hands them to the core, and
   owns the tray menu (including the release command, ADR 0001 rule 8).
4. **Tests.** `Companion.Core.Tests`, `Companion.Link.Tests` and
   `Companion.Config.Tests` run on the Mac and in CI. Core tests use
   in-memory fakes of every port. Link tests use real loopback sockets. The
   SimConnect adapter is verified on the PC only, with the spike's probe and
   spotter runs as its checklist.
5. **Logging.** `Microsoft.Extensions.Logging` to a rolling file under
   `%LOCALAPPDATA%`, with a distinct event id for every error path, so a
   pasted log identifies its source.

### Plugin

6. **Cross-compiled from the Mac with clang-cl.** CMake drives `clang-cl`
   and `lld-link` (Homebrew LLVM and lld) targeting `i686-pc-windows-msvc`,
   against the MSVC CRT and Windows SDK unpacked by `xwin`. clang-cl produces
   MSVC-ABI output, so the DLL links against `EuroScopePlugInDll.lib` and
   exports what EuroScope expects. MinGW-w64 can't: it uses the Itanium C++
   ABI. `xwin` ships only the release CRT, so local builds configure with
   `-DCMAKE_BUILD_TYPE=Release`.
7. **A pure module, tested on the host.** Everything that doesn't need
   `<windows.h>`, GDI+ or the EuroScope SDK (geometry for drawing, message
   handling, the generated protocol header and the vendored
   `nlohmann/json.hpp`) lives in a module with none of those dependencies. Its
   tests build and run with the Mac's own compiler. The SDK-facing class is a
   thin adapter over it, verifiable only in EuroScope.
8. **The EuroScope SDK files are committed, isolated in `plugin/sdk/`.**
   `EuroScopePlugIn.h` and `EuroScopePlugInDll.lib` come with EuroScope, and
   their licence terms aren't clear. While the repository is private,
   committing them lets CI build without a manual step. They stay alone in
   `plugin/sdk/` with a README saying why, so they can be removed and fetched
   from a CI secret instead, if the repository is ever made public.

### Protocol generation

9. `protocol/generate.sh` runs a pinned quicktype version through `npx` and
   writes the C# types into `Companion.Link` and the C++ header into the
   plugin, each marked as generated. Both outputs are committed.

### Toolchain and CI

10. **Mac:** .NET 10 or later SDK (with `EnableWindowsTargeting`, so
   `Companion.App` builds there), CMake, LLVM, lld and xwin, and Node only
   for protocol regeneration.
11. **PC:** the .NET 10 runtime to run the companion, or the SDK to build it
   there, as the spike's README describes.
12. **GitHub Actions**, on every push to `main` and every pull request:
    - **Linux:** run all .NET tests, plugin host tests, and the protocol
      drift check (regenerate, then `git diff --exit-code`).
    - **Windows:** publish the companion for `win-x64`, and build the plugin
      with real MSVC for x86 as the reference build. Both are uploaded as
      artifacts.

## Alternatives rejected

- **One companion project with folders instead of projects.** Simpler, but
  nothing would stop core code from calling SimConnect or WinForms directly.
  Separate projects make the dependency direction a compile error.
- **Ports in their own project.** It adds a project without adding a rule:
  the adapters reference the core either way.
- **The spike as a shared library for the companion.** The spike must stay
  runnable exactly as it was when the ADR 0001 findings were measured, so
  that they can be reproduced after a sim update. Its geometry and bindings
  are copied into the companion once and evolve there. That one-off
  duplication is deliberate.
- **Building on the PC with Visual Studio as the main workflow.** It would
  put every build, and every test run, on the machine that is only needed for
  running the sim. The MSVC build in CI still checks that real MSVC accepts
  the code.
- **MinGW-w64 for the plugin.** Installs easily on the Mac, but produces
  Itanium-ABI output that can't link against `EuroScopePlugInDll.lib`.

## Consequences

- Most of the companion (modes, extrapolation, ownership, liveness, the
  link) gets fast feedback on the Mac. Only the SimConnect adapter and the
  tray UI need the PC.
- `Companion.App` must stay thin enough not to need tests of its own: it
  wires things together and forwards tray clicks to the core.
- The first CI workflow comes with the first code. Until then there is
  nothing for it to check.
- The Mac needs Homebrew `llvm`, `lld` and `xwin` for plugin builds; the
  CI MSVC build is what proves MSVC compatibility beyond what the cross-compile
  can.
- `plugin/sdk/` is a licensing question to revisit before the repository is
  made public.
