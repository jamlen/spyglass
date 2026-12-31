// The profile for each Stream Deck: which of Spyglass's keys and dials go where.
import { TILE, type DialId, type KeyId } from './actions';

/** The fewest keys that can show a page: Back, one more, an item and More. */
export const LEAST_KEYS = 4;

export interface Layout {
  /** The profile's file name. */
  file: string;
  /** The device's number in the plugin's manifest, and its model number, which a profile names. */
  type: number;
  model: string;
  /** Row by row. */
  keys: readonly (readonly (KeyId | typeof TILE)[])[];
  dials?: readonly DialId[];
}

const CONTROLS = [
  ['camera', 'following', 'stop', 'autozoom'],
  ['labels', 'up', 'label-style', 'zoom-in'],
  ['left', 'centre', 'right', 'zoom-out'],
  ['label-colour', 'down', 'save', 'swing'],
] as const satisfies readonly (readonly KeyId[])[];

/** The controls on the left, and to their right two rows of saved views over two of aircraft. */
const wide = (columns: number): KeyId[][] =>
  CONTROLS.map((row, i) => [...row, ...Array<KeyId>(columns - row.length).fill(i < 2 ? 'view' : 'aircraft')]);

const FIFTEEN = [
  ['camera', 'following', 'up', 'zoom-in', 'views'],
  ['nearby', 'left', 'centre', 'right', 'autozoom'],
  ['labels', 'label-style', 'down', 'zoom-out', 'swing'],
] as const satisfies readonly (readonly KeyId[])[];

export const layouts: readonly Layout[] = [
  { file: 'Spyglass', type: 0, model: '20GBA9901', keys: FIFTEEN },
  { file: 'Spyglass Mini', type: 1, model: '20GAI9901', keys: [['camera', 'following', 'autozoom'], ['views', 'nearby', 'labels']] },
  { file: 'Spyglass XL', type: 2, model: '20GAT9901', keys: wide(8) },
  { file: 'Spyglass Mobile', type: 3, model: 'VSD/WiFi', keys: FIFTEEN },
  { file: 'Spyglass Pedal', type: 5, model: '20GBF9901', keys: [['next-view', 'next-aircraft', 'centre']] },
  {
    file: 'Spyglass Plus',
    type: 7,
    model: '20GBD9901',
    keys: [['camera', 'following', 'centre', 'autozoom'], ['views', 'nearby', 'labels', 'label-style']],
    dials: ['dial-aircraft', 'dial-zoom', 'dial-look', 'dial-view'],
  },
  {
    file: 'Spyglass Neo',
    type: 9,
    model: '20GBJ9901',
    keys: [['camera', 'following', 'zoom-in', 'views'], ['labels', 'autozoom', 'zoom-out', 'nearby']],
  },
  {
    file: 'Spyglass Plus XL',
    type: 13,
    model: '20GBX9901',
    keys: wide(9),
    dials: ['dial-aircraft', 'dial-zoom', 'dial-look', 'dial-tilt', 'dial-view', 'dial-labels'],
  },
];

/**
 * For each device, a profile of only tiles. A page of views or aircraft opens on it when the user's own page has too
 * few of Spyglass's keys, as a plugin can't draw on any others. Three pedals are too few for a page.
 */
export const tileLayouts: readonly Layout[] = layouts
  .filter((l) => l.keys.flat().length >= LEAST_KEYS)
  .map((l) => ({ ...l, file: l.file.replace('Spyglass', 'Spyglass Tiles'), keys: l.keys.map((row) => row.map(() => TILE)) }));
