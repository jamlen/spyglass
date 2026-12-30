// Submits the extension built in dist/ to the Chrome Web Store, if it differs from the one there (ADR 0019 rule 8).
// Run by .github/workflows/store.yml, with the item's address in STORE_ITEM and a token in STORE_TOKEN.
// With --check it only says what the store has.
import { execFileSync } from 'node:child_process';
import { cpSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const API = process.env.STORE_API ?? 'https://chromewebstore.googleapis.com';
const { STORE_ITEM: item, STORE_TOKEN: token } = process.env;
if (!item || !token) throw new Error('[STORE-ENV] STORE_ITEM and STORE_TOKEN must be set');

async function call(method, path, body, type) {
  const headers = { Authorization: `Bearer ${token}`, ...(type && { 'Content-Type': type }) };
  const response = await fetch(`${API}/${path}`, { method, body, headers });
  const text = await response.text();
  if (!response.ok) throw new Error(`[STORE-API] ${method} ${path} answered ${response.status}: ${text}`);
  return JSON.parse(text || '{}', 'application/json');
}

const status = () => call('GET', `v2/${item}:fetchStatus`);
const versionOf = (revision) => revision?.distributionChannels?.[0]?.crxVersion;

/** The extension's files by name, without what differs between the store's copy and ours: the key and the version. */
function filesIn(folder) {
  const names = readdirSync(folder, { recursive: true, withFileTypes: true })
    .filter((entry) => entry.isFile())
    .map((entry) => join(entry.parentPath, entry.name).slice(folder.length + 1))
    .sort();
  return names.map((name) => {
    if (name !== 'manifest.json') return [name, readFileSync(join(folder, name), 'base64')];
    const { key, version, ...manifest } = JSON.parse(readFileSync(join(folder, name), 'utf8'));
    return [name, JSON.stringify(manifest)];
  });
}

/** Builds the extension as it was at a version's tag, and returns its files. */
function filesAt(version) {
  const folder = mkdtempSync(join(tmpdir(), 'spyglass-store-'));
  const run = (command, args, cwd) => execFileSync(command, args, { cwd, stdio: 'inherit' });
  run('git', ['worktree', 'add', '--detach', folder, `v${version}`]);
  try {
    run('npm', ['ci', '--no-audit', '--no-fund'], join(folder, 'browser'));
    run('npm', ['run', 'build'], join(folder, 'browser'));
    return filesIn(join(folder, 'browser', 'dist'));
  } finally {
    run('git', ['worktree', 'remove', '--force', folder]);
  }
}

/** The store's package: dist/ without the manifest's key, which is for copies loaded by hand. */
function packageDist() {
  const folder = mkdtempSync(join(tmpdir(), 'spyglass-package-'));
  cpSync('dist', join(folder, 'dist'), { recursive: true });
  const path = join(folder, 'dist', 'manifest.json');
  const { key, ...manifest } = JSON.parse(readFileSync(path, 'utf8'));
  writeFileSync(path, JSON.stringify(manifest, null, 2));
  execFileSync('zip', ['-qr', '../package.zip', '.'], { cwd: join(folder, 'dist') });
  const bytes = readFileSync(join(folder, 'package.zip'));
  rmSync(folder, { recursive: true });
  return bytes;
}

const now = await status();
const published = versionOf(now.publishedItemRevisionStatus);
const submitted = now.submittedItemRevisionStatus;
console.log(`The store has ${published ?? 'no published version'}.`);
if (submitted) console.log(`Submitted: ${versionOf(submitted)}, ${submitted.state}.`);
if (process.argv.includes('--check')) process.exit();

const { version } = JSON.parse(readFileSync('dist/manifest.json', 'utf8'));
if (submitted?.state === 'PENDING_REVIEW' || submitted?.state === 'STAGED')
  throw new Error(
    `[STORE-BUSY] ${versionOf(submitted)} is ${submitted.state}, and cancelling it would lose its place. ` +
      'Run this again once it is published',
  );
if (published === version) {
  console.log('It is this version already: nothing to submit.');
  process.exit();
}
if (published && JSON.stringify(filesAt(published)) === JSON.stringify(filesIn('dist'))) {
  console.log(`The extension hasn't changed since ${published}: nothing to submit.`);
  process.exit();
}

let { uploadState } = await call('POST', `upload/v2/${item}:upload`, packageDist(), 'application/zip');
for (let tries = 0; uploadState === 'IN_PROGRESS' && tries < 30; ++tries) {
  await new Promise((resolve) => setTimeout(resolve, 5000));
  uploadState = (await status()).lastAsyncUploadState;
}
if (uploadState !== 'SUCCEEDED') throw new Error(`[STORE-UPLOAD] the upload ended as ${uploadState}`);
const { state, warningInfo } = await call('POST', `v2/${item}:publish`, '{}', 'application/json');
if (warningInfo) console.log(`::warning::${JSON.stringify(warningInfo)}`);
console.log(`Submitted ${version}: ${state}. The store publishes it once it passes review.`);
