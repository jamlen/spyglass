# 0019: GitHub Actions publishes; pull requests are still checked locally

- Status: Proposed
- Date: 2026-12-29
- Supersedes: ADR 0004 rule 1

## Context

ADR 0004 allowed no workflows, to save the account's GitHub Actions minutes.
The repository is now public (ADR 0017), and minutes on GitHub's standard
runners are free for public repositories.

Release 0.2.0 was put together by hand from builds made on two computers, and
its installers came from different commits. A published release here can't be
changed, so a mistake in one costs a new version.

## Decision

1. **Workflows only publish.** `release.yml` builds releases, and another may
   publish the website. Neither runs on pull requests, which
   `scripts/check.sh` still checks (ADR 0004 rules 2 to 4).
2. **Pushing a tag `v<version>` builds every file of the release** from that
   commit, with `installer/build.sh` on a Mac runner and Inno Setup on a
   Windows one, and puts them in a draft release with their checksums. If the
   workflow has already built that same commit by hand, on `main` or a
   `release/` branch, and still has all its files, the draft gets those files
   and nothing is built again.
3. **A person publishes the draft**, after trying the files.
4. **A version tag must be on `main` or a `release/` branch**, and match the
   version in the code. GitHub's rules can't tie a tag to a branch, so the
   workflow checks it before building. A ruleset lets only the repository's
   admins create, move or delete `v` tags.
5. **`release/` branches are protected as `main` is**: changed only through
   pull requests, with no force pushes and no deletion. One is only needed to
   fix an old version once `main` has moved on.
6. **The EuroScope SDK's files are secrets of the `release` environment**,
   which only `main`, `release/` branches and version tags can use. So no pull
   request can reach them. No step prints, caches or uploads them, and
   compiler errors there don't quote them.
7. **Each action is pinned to a commit, and Inno Setup to a checksum.** The
   compilers come from Homebrew, at its current versions, as on the Mac.
8. **Publishing a release submits the browser extension to the Chrome Web
   Store**, with `store.yml`, when its files differ from those of the store's
   version. Google's review follows, and the store publishes it after that. The
   workflow never cancels a review that is under way: it fails, and is run again
   once that version is out. Google trusts this repository's `release`
   environment directly, so no key is stored.

## Alternatives rejected

- **Publishing without a draft.** Nobody would have run the files before they
  became permanent.
- **Always building again for the tag.** It gives files that nobody has tried in
  place of ones somebody may have, and GitHub's Macs can take half an hour
  to come free.
- **Building everything on Linux.** Apple's `pkgbuild` and `productbuild` only
  run on a Mac, and the Windows toolchain is set up for the same Mac.
- **Keeping the SDK's files in a private repository.** The workflow would need
  a key to that repository, which is one more secret and gives more away.
- **Submitting the extension with every release.** Most releases don't change
  it, and each review can take days.
- **A key file for the store as a secret.** It would work from anywhere, for as
  long as nobody replaced it.
- **Moving `check.sh` to Actions too.** It would show contributors' results
  without a Mac, but that is a separate decision.

## Consequences

- A new version of a Homebrew compiler can break a release build. Running the
  workflow by hand first shows that before there is a tag.
- A wrong tag starts a run that fails at its first step. An admin deletes the
  tag.
- Whoever changes the EuroScope SDK's version updates the secrets too.
