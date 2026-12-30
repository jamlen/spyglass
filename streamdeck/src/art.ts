// Draws the keys and the dials' part of the touch strip, as SVG that needs no font (glyphs.py).
import glyphs from './glyphs.json';

export const NAVY = '#12233f';
export const AMBER = '#ffaa00';
export const GREEN = '#5fd38a';
export const WHITE = '#ffffff';
export const MIST = '#9fb0cc';
export const SKY = '#7cc8ff';
// Where an aircraft is in its flight, with SKY for flying.
export const STAND = '#8695ae';
export const TAXI = '#5fd38a';
export const DEPARTING = '#b9a0ff';
export const APPROACH = '#ff86c4';

type Weight = keyof typeof glyphs;
type Glyph = [advance: number, path: string];
const outlines = glyphs as unknown as Record<Weight, Record<string, Glyph>>;

const AIRCRAFT =
  'M0-100C12-100 20-84 20-66V-32L96 20V50L20 30V60L44 80V100L0 88L-44 100V80L-20 60V30L-96 50V20L-20-32V-66C-20-84-12-100 0-100Z';

const glyph = (c: string, weight: Weight): Glyph => outlines[weight][c] ?? outlines[weight]['?']!;

const widthOf = (text: string, weight: Weight): number =>
  [...text].reduce((sum, c) => sum + glyph(c, weight)[0], 0) / 100;

interface TextStyle {
  size?: number;
  colour?: string;
  weight?: Weight;
  /** The middle of the text, and the most it may be wide: it is made smaller to fit. */
  x?: number;
  room?: number;
}

/** `text` centred, with its baseline at `y`. */
export function text(value: string, y: number, style: TextStyle = {}): string {
  const { colour = WHITE, weight = 'bold', x = 50, room = 92 } = style;
  const wide = widthOf(value, weight);
  const size = Math.min(style.size ?? 17, wide > 0 ? room / wide : Infinity);
  let at = x - (wide * size) / 2;
  let out = '';
  for (const c of value) {
    const [advance, path] = glyph(c, weight);
    if (path) out += `<path transform="translate(${at.toFixed(2)} ${y}) scale(${(size / 100).toFixed(4)})" d="${path}"/>`;
    at += (advance * size) / 100;
  }
  return `<g fill="${colour}">${out}</g>`;
}

/** `value` in dark letters on a band of `colour`, from `y` down. */
export const band = (value: string, y: number, colour: string): string =>
  `<rect x="6" y="${y}" width="88" height="17" rx="4" fill="${colour}"/>` + text(value, y + 13.5, { size: 14.5, colour: NAVY, room: 80 });

export const line = (path: string, colour = WHITE): string =>
  `<path d="${path}" fill="none" stroke="${colour}" stroke-width="6" stroke-linecap="round" stroke-linejoin="round"/>`;

export const ring = (y: number, r: number, colour: string): string =>
  `<circle cx="50" cy="${y}" r="${r}" fill="none" stroke="${colour}" stroke-width="6"/>`;

export const dot = (y: number, r: number, colour: string): string => `<circle cx="50" cy="${y}" r="${r}" fill="${colour}"/>`;

/** An aircraft from above, with its nose to `heading`. */
export const aircraft = (x: number, y: number, scale: number, heading: number, colour = WHITE): string =>
  `<path transform="translate(${x} ${y}) rotate(${heading}) scale(${scale})" d="${AIRCRAFT}" fill="${colour}"/>`;

export const arrow = (heading: number): string =>
  `<g transform="rotate(${heading} 50 50)">${line('M50 70V30M32 47L50 29L68 47')}</g>`;

/** A saved view, with a tick the way it faces, as on EuroScope's radar screen. */
export const viewMark = (heading: number, colour: string): string =>
  `<g transform="rotate(${heading} 50 28)">${line('M50 28V10', colour)}</g><rect x="42" y="20" width="16" height="16" fill="${colour}"/>`;

/** A setting: what it is, and what it is set to. */
export const setting = (name: string, value: string, on: boolean): string =>
  text(name, 30, { size: 15, colour: MIST, weight: 'plain' }) + text(value, 64, { size: 24, colour: on ? AMBER : WHITE });

const svg = (width: number, height: number, inside: string): string =>
  `<svg xmlns="http://www.w3.org/2000/svg" width="${width * 1.44}" height="${height * 1.44}" viewBox="0 0 ${width} ${height}">${inside}</svg>`;

const faded = (art: string, dim: boolean): string => (dim ? `<g opacity="0.3">${art}</g>` : art);

/** A whole key; without art it is black, as an unused one is. */
export const keySvg = (art: string, dim = false): string =>
  svg(100, 100, `<rect width="100" height="100" fill="${art ? NAVY : '#000000'}"/>${faded(art, dim)}`);

/** A dial's part of the touch strip. */
export function dialSvg(name: string, value: string, colour: string, dim: boolean): string {
  const words = text(name, 36, { size: 22, colour: MIST, weight: 'plain', x: 100, room: 180 }) + text(value, 74, { size: 32, colour, x: 100, room: 184 });
  return svg(200, 100, `<rect width="200" height="100" fill="#000000"/>${faded(words, dim)}`);
}

/** An icon for Stream Deck's list of actions: `art` in white alone, as Elgato asks. */
export const listSvg = (art: string): string =>
  `<svg xmlns="http://www.w3.org/2000/svg" width="20" height="20" viewBox="0 0 100 100">${art.replace(/#[0-9a-f]{6}/g, WHITE)}</svg>`;
