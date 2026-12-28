// Builds the extension into dist/, ready for "Load unpacked"; with --tests, the unit tests into build/tests/.
import { build } from 'esbuild';
import { cp, readdir, rm } from 'node:fs/promises';

const common = { bundle: true, target: 'chrome120', logLevel: 'warning' };

if (process.argv.includes('--tests')) {
  const out = 'build/tests';
  await rm(out, { recursive: true, force: true });
  const tests = (await readdir('tests')).filter((name) => name.endsWith('.test.ts'));
  await build({
    ...common,
    target: 'node20',
    entryPoints: tests.map((name) => `tests/${name}`),
    outdir: out,
    outExtension: { '.js': '.mjs' },
    format: 'esm',
    platform: 'node',
    packages: 'external',
  });
} else {
  await rm('dist', { recursive: true, force: true });
  await cp('static', 'dist', { recursive: true });
  // One classic script each: a content script can't import.
  await build({
    ...common,
    entryPoints: ['src/worker.ts', 'src/reader.ts', 'src/options.ts', 'src/menu.ts', 'src/map.ts', 'src/overlay.ts'],
    outdir: 'dist',
    format: 'iife',
  });
}
