// A QR code of up to 53 characters: version 3, the lowest error correction, mask 0 (ISO/IEC 18004).
const kSize = 29;
const kData = 55;
const kCheck = 15;

/** The check bytes of `data`, by Reed and Solomon over GF(256). */
function checkOf(data: number[]) {
  const times = (a: number, b: number) => {
    let product = 0;
    for (let bit = 7; bit >= 0; bit--) product = ((product << 1) ^ ((product >> 7) * 0x11d)) ^ (((b >> bit) & 1) * a);
    return product;
  };
  const divisor: number[] = Array(kCheck).fill(0);
  divisor[kCheck - 1] = 1;
  for (let i = 0, root = 1; i < kCheck; i++, root = times(root, 2))
    for (let j = 0; j < kCheck; j++) divisor[j] = times(divisor[j]!, root) ^ (divisor[j + 1] ?? 0);
  const rest: number[] = Array(kCheck).fill(0);
  for (const byte of data) {
    const factor = byte ^ rest.shift()!;
    rest.push(0);
    divisor.forEach((d, i) => { rest[i]! ^= times(d, factor); });
  }
  return rest;
}

/** Its rows from the top, true where it is dark. `text` is ASCII. */
export function qr(text: string): boolean[][] {
  if (text.length > kData - 2) throw new Error(`[UI-QR] too long: ${text.length}`);
  const bits = [0b0100, text.length >> 4, text.length & 15, ...[...text].flatMap((c) => [c.charCodeAt(0) >> 4, c.charCodeAt(0) & 15]), 0];
  const data = Array.from({ length: bits.length / 2 }, (_, i) => (bits[i * 2]! << 4) | bits[i * 2 + 1]!);
  for (let i = 0; data.length < kData; i++) data.push(i % 2 ? 0x11 : 0xec);
  const bytes = [...data, ...checkOf(data)];

  const dark = Array.from({ length: kSize }, () => Array<boolean>(kSize).fill(false));
  const fixed = Array.from({ length: kSize }, () => Array<boolean>(kSize).fill(false));
  const set = (row: number, column: number, on: boolean) => {
    if (row < 0 || column < 0 || row >= kSize || column >= kSize) return;
    dark[row]![column] = on;
    fixed[row]![column] = true;
  };
  for (let i = 0; i < kSize; i++) { set(6, i, i % 2 === 0); set(i, 6, i % 2 === 0); }
  const square = (row: number, column: number, reach: number, isDark: (ring: number) => boolean) => {
    for (let r = -reach; r <= reach; r++) for (let c = -reach; c <= reach; c++) set(row + r, column + c, isDark(Math.max(Math.abs(r), Math.abs(c))));
  };
  for (const [row, column] of [[3, 3], [3, kSize - 4], [kSize - 4, 3]] as const) square(row, column, 4, (ring) => ring !== 2 && ring !== 4);
  square(22, 22, 2, (ring) => ring !== 1);
  // Which error correction and mask, twice: 01 000, and its check bits.
  const format = 0b111011111000100;
  for (let i = 0; i < 15; i++) {
    const on = ((format >> i) & 1) === 1;
    if (i < 8) set(i < 6 ? i : i + 1, 8, on); else set(8, i === 8 ? 7 : 14 - i, on);
    if (i < 8) set(8, kSize - 1 - i, on); else set(kSize - 15 + i, 8, on);
  }
  set(kSize - 8, 8, true);

  let i = 0;
  for (let right = kSize - 1; right > 0; right -= 2) {
    if (right === 6) right = 5;
    const up = ((right + 1) & 2) === 0;
    for (let step = 0; step < kSize; step++) {
      const row = up ? kSize - 1 - step : step;
      for (const column of [right, right - 1]) {
        if (fixed[row]![column]) continue;
        const bit = (((bytes[i >> 3] ?? 0) >> (7 - (i & 7))) & 1) === 1;
        dark[row]![column] = bit !== ((row + column) % 2 === 0);
        i++;
      }
    }
  }
  return dark;
}

/** It as a picture, with the white around it that a camera needs. */
export function qrPicture(text: string) {
  const path = qr(text).flatMap((row, y) => row.map((on, x) => (on ? `M${x} ${y}h1v1h-1z` : ''))).join('');
  return `<svg viewBox="-4 -4 ${kSize + 8} ${kSize + 8}" shape-rendering="crispEdges" aria-hidden="true"><path fill="#fff" d="M-4-4h${kSize + 8}v${kSize + 8}h-${kSize + 8}z"/><path d="${path}"/></svg>`;
}
