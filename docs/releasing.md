# Making a release

[ADR 0019](adr/0019-actions-publish.md) says why it works this way.

1. In a pull request, set the new version in `spyglass/CMakeLists.txt` and
   `browser/static/manifest.json`, and merge it.
2. To try the build before tagging, open
   [Actions → Release](https://github.com/jamlen/spyglass/actions/workflows/release.yml)
   and choose **Run workflow**. The files are at the bottom of the run's page.
3. Tag the commit on `main`:

   ```bash
   git fetch origin
   git tag v0.3.0 origin/main
   git push origin v0.3.0
   ```

4. When the run ends, open the draft in
   [Releases](https://github.com/jamlen/spyglass/releases), try the installers,
   and edit the notes. Then publish it. After that neither its files nor its tag
   can be changed, so a fix is a new version.

If a run fails for a reason outside the code, re-run it. If the code is wrong,
delete the draft and the tag, fix it, and tag again.

## Fixing an old version

When `main` has changes that shouldn't go out yet, branch from the old tag, and
make the fix in pull requests to that branch:

```bash
git push origin v0.3.0^{commit}:refs/heads/release/0.3
```

Then tag `origin/release/0.3` as `v0.3.1`. Bring the fix to `main` too.

## Settings it needs

These are in the repository's settings, not in its files:

- **Environment `release`**, for the branches `main` and `release/*` and the tags
  `v*`, with two secrets made from the [SDK files](../README.md#sdk-files):

  ```bash
  gzip -9c ~/.euroscope-sdk/EuroScopePlugIn.h | base64 | gh secret set EUROSCOPE_PLUGIN_H --env release
  gzip -9c ~/.euroscope-sdk/EuroScopePlugInDll.lib | base64 | gh secret set EUROSCOPE_PLUGIN_LIB --env release
  ```

- **Ruleset for `release/**` branches**: the same rules as `main`.
- **Ruleset for `v*` tags**: only admins create, update or delete them.
