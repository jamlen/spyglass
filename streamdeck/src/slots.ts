/**
 * Which of `wanted`, best first, is on each key. One that was there keeps its key while it is among the first
 * `room + slack`, so it can't move as a finger comes down; the best of the rest take the keys left over. Without
 * `room` there is a key for each.
 */
export function keep(before: readonly (string | null)[], wanted: readonly string[], room = Infinity, slack = 0): (string | null)[] {
  const may = new Set(wanted.slice(0, room + slack));
  const keys = before.slice(0, room).map((name) => (name !== null && may.has(name) ? name : null));
  const shown = new Set(keys);
  for (const name of wanted) {
    if (shown.has(name)) continue;
    const free = keys.indexOf(null);
    if (free >= 0) keys[free] = name;
    else if (keys.length < room) keys.push(name);
    else break;
    shown.add(name);
  }
  return keys;
}
