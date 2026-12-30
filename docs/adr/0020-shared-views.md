# 0020: Share saved views as zip files, checked in memory and merged without changing the user's own

- Status: Proposed
- Date: 2026-12-29

## Context

Users want to give each other their saved views, ideally as uploads on
flightsim.to, which takes only `.zip` and `.rar` files. Whoever downloads one
should be able to drop it on Spyglass's window, a terminal. When a file is
dropped on a terminal, it types the file's path and nothing else. The program
isn't told, and the line isn't its until Enter is pressed.

A shared file comes from a stranger, so it can hold anything.

## Decision

1. **The zip holds `positions.json`, in the format of the app's own file**, and
   a `README.txt` that says how to add the views. The import takes
   `positions.json` from any folder in the zip, several together, and leaves
   other files alone, so an author can add pictures. It also takes a
   `positions.json` by itself, as Safari unpacks downloads.
2. **A full path typed alone is an import.** That makes a dropped file work,
   after Enter. `position import <zip>` does the same.
3. **Nothing is unpacked to disk.** The views are read in memory, at most 2 MB of
   them, and checked against the saved-views schema. One at an altitude or zoom
   no camera can have is left out. Messages never quote what the file holds.
4. **An import never changes a view the user has.** One with a name already
   used gets a number, such as `tower-2`. The same view under the same name is
   skipped, so importing a file twice adds nothing.
5. **Only views are shared**, never the settings kept in the same file.
   `position export` leaves them out, and the import ignores them.
6. **Both work only in Spyglass's own window**, so the link to EuroScope
   (ADR 0013) doesn't change. Reading and merging know nothing of the console,
   so another front end can use them.
7. **[miniz](https://github.com/richgel999/miniz) reads and writes the zips.** It
   is one MIT-licensed source file, with no build of its own.

## Alternatives rejected

- **Reading keys one at a time, to import without Enter.** Spyglass would have
  to redo the line editing and history the terminal gives.
- **Asking what to do with each name already used.** Keeping both loses nothing,
  and `position delete` removes the one not wanted.
- **Our own code to unpack zips.** Unpacking hostile files is where such code
  goes wrong.

## Consequences

- The app's own views file may now be up to 16 MB. It was held to a datagram's
  8 KB, so some 50 views would have failed to load at the next start.
- A shared file can't be updated in place: a corrected view arrives beside the
  old one, with a number.
