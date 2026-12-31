# Making a release

[ADR 0019](adr/0019-actions-publish.md) says why it works this way.

1. In a pull request, set the new version in `spyglass/CMakeLists.txt` and
   `browser/static/manifest.json`, and merge it.
2. To try the build before tagging, open
   [Actions → Release](https://github.com/jamlen/spyglass/actions/workflows/release.yml)
   and choose **Run workflow**. The files are at the bottom of the run's page
   for 7 days. If you tag the same commit in that time, the release uses them and
   doesn't build again.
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

5. If the browser extension changed, publishing also submits it to the
   [Chrome Web Store](https://chromewebstore.google.com/detail/spyglass/lkjkfkbedllbpllgagpcmlhphldemonm).
   See [Actions → Submit the extension](https://github.com/jamlen/spyglass/actions/workflows/store.yml).
   If it fails because a version is still in review, run it again with the new
   version's tag once that one is out.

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

### The Chrome Web Store

Submitting the extension needs a Google service account that only this
repository's `release` environment can use. Once, signed in to
[Google Cloud Shell](https://shell.cloud.google.com) with any Google account, and
with the [Chrome Web Store API's terms](https://console.developers.google.com/terms/chromewebstore)
accepted:

```bash
(
set -e
project=spyglass-store-$RANDOM
account=spyglass-store@$project.iam.gserviceaccount.com
gcloud projects create $project --name="Spyglass store"
gcloud config set project $project
gcloud services enable iam.googleapis.com iamcredentials.googleapis.com sts.googleapis.com chromewebstore.googleapis.com
gcloud iam service-accounts create spyglass-store --display-name="Submits the extension"
gcloud iam workload-identity-pools create github --location=global
gcloud iam workload-identity-pools providers create-oidc spyglass \
  --location=global --workload-identity-pool=github \
  --issuer-uri=https://token.actions.githubusercontent.com \
  --attribute-mapping=google.subject=assertion.sub,attribute.repository_id=assertion.repository_id \
  --attribute-condition="assertion.repository_id == '1515569877' && assertion.environment == 'release'"
pool=$(gcloud iam workload-identity-pools describe github --location=global --format='value(name)')
sleep 10 # a new account isn't found at once
gcloud iam service-accounts add-iam-policy-binding $account --role=roles/iam.workloadIdentityUser \
  --member="principalSet://iam.googleapis.com/$pool/attribute.repository_id/1515569877"
echo "STORE_SERVICE_ACCOUNT=$account"
echo "STORE_IDENTITY_PROVIDER=$pool/providers/spyglass"
)
```

Then:

1. In the [store's dashboard](https://chrome.google.com/webstore/devconsole),
   under **Account**, add the service account's address. The publisher ID is
   under **Publisher → Settings**.
2. In the repository's **Settings → Secrets and variables → Actions →
   Variables**, add `STORE_SERVICE_ACCOUNT` and `STORE_IDENTITY_PROVIDER` as
   printed, and `STORE_PUBLISHER_ID`. None of them is secret.
3. Run **Submit the extension** from the Actions page with no tag. It only
   reads what the store has, which shows that the setup works.
