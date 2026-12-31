// Builds the page into dist/index.html, one file with its script, style and fonts in it. With a file's name, as
// CMake gives, it goes there instead, as the program's page.h; with --tests, the unit tests go into build/tests/.
import { build } from 'esbuild';
import { dirname } from 'node:path';
import { mkdir, readFile, readdir, rm, writeFile } from 'node:fs/promises';

const common = { bundle: true, logLevel: 'warning' };
process.chdir(import.meta.dirname);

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
    loader: { '.html': 'text' },
  });
} else {
  // WKWebView is as old as the Mac's system, back to macOS 12.
  const bundled = async (entry, options = {}) => {
    const { outputFiles } = await build({
      ...common, entryPoints: [entry], write: false, minify: true, target: ['chrome120', 'safari15'], ...options,
    });
    return outputFiles[0].text.trim();
  };
  const style = await bundled('src/style.css', { loader: { '.woff2': 'dataurl' } });
  const script = await bundled('src/main.ts', { format: 'iife' });
  // Functions, as a `$` in a replacement text means something.
  const page = (await readFile('src/index.html', 'utf8'))
    .replace('/* style.css */', () => style)
    .replace('/* main.ts */', () => script.replaceAll('</script', '<\\/script'));
  const [header] = process.argv.slice(2);
  if (header) {
    await mkdir(dirname(header), { recursive: true });
    await writeFile(header, inCpp(page));
  } else {
    await mkdir('dist', { recursive: true });
    await writeFile('dist/index.html', page);
  }
}

// As numbers, as a compiler needn't take a string this long.
function inCpp(page) {
  const bytes = [...Buffer.from(page), 0].join(',').replace(/(.{1,110}),/g, '$1,\n');
  return `// Made from ui/ by ui/build.mjs. Do not edit.
#pragma once

namespace spyglass::window {

/// The page, in UTF-8, ending in a zero.
inline constexpr unsigned char kPageBytes[] = {
${bytes}};
inline const char* const kPage = reinterpret_cast<const char*>(kPageBytes);

}  // namespace spyglass::window
`;
}
