# 0018: Talk to MSFS with our own client, under the LGPL, in place of SimConnect.dll

- Status: Proposed
- Date: 2026-12-28
- Supersedes: ADR 0008 rule 4's "calls SimConnect's C API directly"

## Context

Spyglass reached MSFS through `SimConnect.dll`, which the installer has to
carry. Microsoft's SDK licence allows only "distributable code" to be shared,
and doesn't say what that is. Developers have asked since June 2026, and
Asobo has passed the question to Microsoft, with no answer.

The DLL only turns calls into messages on a named pipe.
[node-simconnect](https://github.com/EvenAR/node-simconnect), under the
LGPL-3.0, does the same in TypeScript without it, and covers every call
Spyglass makes: the MSFS 2024 camera calls and CommBus included.

## Decision

1. **`spyglass-msfs.dll` takes the place of `SimConnect.dll`.** It is a C++
   port of the parts of node-simconnect that Spyglass needs, in
   `spyglass/msfs/client/`.
2. **It is under the LGPL-3.0, in a folder and a DLL of its own.** The rest of
   Spyglass stays under the MIT licence. Installers carry the LGPL and GPL
   texts, and anyone can put their own build of the DLL in its place.
3. **Nothing in it comes from Microsoft's SDK**, whose licence bars reverse
   engineering. A new call is ported from node-simconnect, never worked out
   from the DLL or its traffic.
4. **It never waits for MSFS.** Calls are queued. More than 4 MB waiting means
   MSFS has stopped reading, and the connection is given up.
5. **It connects only to MSFS on the same PC**, by its named pipe.
   `SimConnect.cfg` is no longer read.

## Alternatives rejected

- **Loading a copy already on the PC.** MSFS doesn't install one, so everyone
  would need the SDK.
- **The SDK's static library.** It is the same code, with the same question.
- **node-simconnect itself, in a helper program.** A second program to ship and
  keep running, and another step in every frame's aim.
- **An MIT client.** This one is derived from LGPL code, so it can't be.

## Consequences

- Windows builds no longer need the SimConnect SDK files.
- If MSFS changes its protocol, we follow node-simconnect or fix it ourselves,
  where a new `SimConnect.dll` would have done. The camera calls are the newest
  part, and so the likeliest to change.
