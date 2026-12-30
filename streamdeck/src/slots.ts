/** Which of `wanted` is on each key. One that was there keeps its key, so it can't move as a finger comes down. */
export function keep(before: readonly (string | null)[], wanted: readonly string[]): (string | null)[] {
  const may = new Set(wanted);
  const keys = before.map((name) => (name !== null && may.has(name) ? name : null));
  const shown = new Set(keys);
  for (const name of wanted) {
    if (shown.has(name)) continue;
    const free = keys.indexOf(null);
    if (free >= 0) keys[free] = name;
    else keys.push(name);
    shown.add(name);
  }
  return keys;
}

/** The callsigns, the nearest first. Those as far away as each other stay in the order they had `before`. */
export function byDistance(before: readonly string[], all: readonly { callsign: string; distanceNm: number }[]): string[] {
  const place = new Map(before.map((callsign, i) => [callsign, i]));
  const was = (callsign: string) => place.get(callsign) ?? before.length;
  return [...all].sort((a, b) => a.distanceNm - b.distanceNm || was(a.callsign) - was(b.callsign)).map((a) => a.callsign);
}
