# The MSFS client

`spyglass-msfs.dll`: the part of the SimConnect protocol Spyglass needs to
talk to MSFS 2024, over its named pipe. It takes the place of Microsoft's
`SimConnect.dll` (ADR 0018), and nothing here comes from Microsoft's SDK.

## Licence

This folder is under the GNU Lesser General Public License, version 3 or
later ([LGPL](LICENSE.LGPL-3.0.txt), and the [GPL](LICENSE.GPL-3.0.txt) it
builds on). The rest of Spyglass is under the MIT licence.

Its source is this folder of the Spyglass repository, at the tag of the version
you have: https://github.com/jamlen/spyglass/tree/main/spyglass/msfs/client

It is a C++ port of part of
[node-simconnect](https://github.com/EvenAR/node-simconnect) 4.2.1 by Even
Arneberg Rognlien and its contributors, itself a port of
[jsimconnect](https://github.com/mharj/jsimconnect) by lc0277. Changed by
James Allen, 2026: rewritten in C++, only the calls Spyglass makes, and its
own pipe handling.

You may change this DLL and use yours with Spyglass: build it from that
folder (`cmake --build <build> --target spyglass_msfs_client`) and put it
beside `spyglass.exe`.

## How it works

- `client.h` is all Spyglass sees: C functions, and the layout of the
  messages MSFS sends.
- `src/packets.h` builds what is sent and cuts what arrives into messages.
- `src/connection.h` has the calls, over any `Transport`; the host tests give
  it one that never leaves memory.
- `src/pipe_windows.cpp` is the pipe. It never waits, so a frozen MSFS can't
  hold Spyglass up.

To add a call, port it from node-simconnect. Don't work it out from
Microsoft's DLL: its licence bars reverse engineering.
