// Writes <ICAO>.png for every airline in Soaring Symbols (soaring-symbols on npm) that has a logo, to put
// in %LOCALAPPDATA%\Spyglass\logos. The logos are their airlines' trademarks, here to identify the
// airline: for your own use, never to commit or ship.
//
// Usage: npm ci && npm run make -- <folder>
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { Resvg } from "@resvg/resvg-js";

const out = process.argv[2];
if (!out) {
  console.error("usage: npm run make -- <folder>");
  process.exit(2);
}
mkdirSync(out, { recursive: true });

// The space for a logo on the label (kLogoBox in overlay/src/draw.cpp), at four times its size, enough for
// a 4K screen.
const BOX = { width: 146 * 4, height: 30 * 4 };
// Airlines flying under another's brand.
const SAME_AS = { CFE: "BAW", EJU: "EZY", EZS: "EZY", TVF: "TRA" };

const dist = dirname(fileURLToPath(import.meta.resolve("soaring-symbols")));
const airlines = JSON.parse(readFileSync(join(dist, "airlines.json"), "utf8"));

// The drawing alone, without the margin around it, as large as fits the box.
function render(svg) {
  const box = new Resvg(svg).getBBox();
  if (!box || !(box.width > 0 && box.height > 0)) return undefined;
  const scale = Math.min(BOX.width / box.width, BOX.height / box.height);
  const resvg = new Resvg(svg, { fitTo: { mode: "zoom", value: scale } });
  resvg.cropByBBox(box);
  return { png: resvg.render().asPng(), area: box.width * box.height * scale * scale };
}

const written = new Set();
const isCargo = (a) => /cargo/i.test(a.business_model ?? "") || /cargo/i.test(a.name);
// A passenger airline before the cargo one that shares its code.
for (const a of [...airlines].sort((x, y) => isCargo(x) - isCargo(y))) {
  if (!/^[A-Z]{3}$/.test(a.icao ?? "") || written.has(a.icao)) continue;
  const drawings = ["logo", "logo-stacked"]
    .map((kind) => join(dist, "airlines", a.slug, `${kind}.svg`))
    .filter(existsSync)
    .map((file) => render(readFileSync(file, "utf8")))
    .filter(Boolean)
    .sort((x, y) => y.area - x.area);
  if (!drawings.length) continue;
  writeFileSync(join(out, `${a.icao}.png`), drawings[0].png);
  written.add(a.icao);
}
for (const [code, brand] of Object.entries(SAME_AS)) {
  if (written.has(code) || !written.has(brand)) continue;
  copyFileSync(join(out, `${brand}.png`), join(out, `${code}.png`));
  written.add(code);
}
console.log(`${written.size} logos in ${out}`);
