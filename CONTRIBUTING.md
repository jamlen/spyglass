# Contributing

Report bugs as [issues](https://github.com/jamlen/spyglass/issues). Questions and
ideas go in [Discussions](https://github.com/jamlen/spyglass/discussions). For a
security problem, see [SECURITY.md](SECURITY.md) instead. Please be kind to each
other: rude or abusive posts are removed.

## Before a pull request

- Open an issue first for anything bigger than a small fix, so we can agree on
  the approach.
- A decision that shapes the structure or the messages between the parts needs
  a record in [`docs/adr/`](docs/adr/README.md).
- Add tests for what you change.
- Run `scripts/check.sh` if you have a Mac. It needs EuroScope's SDK files
  ([README](README.md#sdk-files)). Without them, run what you can and say in the
  pull request what you ran and which sim you tried it in.
- Follow [Conventional Commits](https://www.conventionalcommits.org) in commit
  messages and the pull request's title, such as `fix: keep the label on screen`
  or `docs: link to Discussions`. Name the branch the same way, such as
  `docs/link-discussions`. Pull requests are squashed, so the title becomes the
  commit on `main`.

## Never commit

- EuroScope's or Microsoft's SDK files (ADR 0017).
- Airline logos: they are trademarks.
- Code worked out from Microsoft's `SimConnect.dll` (ADR 0018).
- Logs or screenshots with someone's name, email address or VATSIM ID.

## Licence

By contributing you agree that your work is under the licence of the folder it
is in: the LGPL-3.0-or-later for `spyglass/msfs/client/`, and [MIT](LICENSE)
for the rest.
