// Builds the plugin into dist/: elgato/ for Stream Deck, with the .streamDeckPlugin that installs it, and mirabox/ for
// Stream Dock and the software made from it, with a zip of it. With --tests, the unit tests into build/tests/.
import { build } from 'esbuild';
import { cp, mkdir, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { dirname, join } from 'node:path';

const common = { bundle: true, platform: 'node', format: 'esm', target: 'node20', logLevel: 'warning' };

async function plugin(product, files, packed) {
  const { pack, PLUGIN } = await import('./build/package.mjs');
  const out = join('dist', product, `${PLUGIN}.sdPlugin`);
  if (product === 'elgato') await cp('static', out, { recursive: true });
  await cp('../site/static/fonts/LICENSE.txt', join(out, 'licences/Overpass.txt'));
  await cp('../LICENSE', join(out, 'licences/Spyglass.txt'));
  await cp('node_modules/ws/LICENSE', join(out, 'licences/ws.txt'));
  await build({
    ...common,
    // CommonJS, as Stream Dock may be too old for anything else.
    format: 'cjs',
    entryPoints: ['src/plugin.ts'],
    outfile: join(out, 'bin/plugin.js'),
    define: { STREAM_DOCK: String(product === 'mirabox') },
    // ws's optional native helpers, which it does without.
    external: ['bufferutil', 'utf-8-validate'],
  });
  // Whatever folder it is under, Node takes it for CommonJS.
  await writeFile(join(out, 'bin/package.json'), '{ "type": "commonjs" }\n');
  for (const [path, content] of Object.entries(files)) {
    await mkdir(dirname(join(out, path)), { recursive: true });
    await writeFile(join(out, path), content);
  }
  const folder = {};
  for (const file of await readdir(out, { recursive: true, withFileTypes: true })) {
    if (!file.isFile()) continue;
    const path = join(file.parentPath, file.name);
    folder[path.slice(out.length + 1).replaceAll('\\', '/')] = new Uint8Array(await readFile(path));
  }
  await writeFile(join('dist', packed), pack(folder));
}

await rm('build', { recursive: true, force: true });
if (process.argv.includes('--tests')) {
  const tests = (await readdir('tests')).filter((name) => name.endsWith('.test.ts'));
  await build({
    ...common,
    entryPoints: tests.map((name) => `tests/${name}`),
    outdir: 'build/tests',
    outExtension: { '.js': '.mjs' },
    packages: 'external',
  });
} else {
  await rm('dist', { recursive: true, force: true });
  const version = /^project\(Spyglass VERSION ([\d.]+) /m.exec(await readFile('../spyglass/CMakeLists.txt', 'utf8'))[1];
  const icon = await readFile('../icon/spyglass.svg', 'utf8');
  await build({ ...common, entryPoints: ['src/package.ts'], outfile: 'build/package.mjs', packages: 'external' });
  const { deckFiles, dockFiles } = await import('./build/package.mjs');
  await plugin('elgato', deckFiles(version, icon), `Spyglass-${version}.streamDeckPlugin`);
  await plugin('mirabox', dockFiles(version, icon), `Spyglass-${version}-stream-dock.zip`);
}
