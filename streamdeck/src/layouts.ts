// The profile for each Stream Deck: which of Spyglass's keys and dials go where.
import type { DialId, KeyId } from './actions';

export interface Layout {
  /** The profile's file name. */
  file: string;
  /** The device's number in the plugin's manifest, and its model number, which a profile names. */
  type: number;
  model: string;
  /** Row by row. */
  keys: readonly (readonly KeyId[])[];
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
