import type { DeckStatus } from '../../protocol/generated/streamdeck/messages';
import type { KeyId } from '../src/actions';
import type { Key } from '../src/deck';
import type { Layout } from '../src/layouts';

const views = ['tower', 't5-roof', '27l-final', 'runway-09l', 'cargo', 't2-gates', 'maintenance', 'north-side', 'view-1'];
const aircraft = ['BAW31A', 'EZY82KP', 'DLH4F', 'UAE1', 'KLM12', 'VIR3N', 'SHT8', 'RYR99', 'EIN5C'];

/** Spyglass at Heathrow, holding the camera, with nine views and nine aircraft. */
export function status(change: Partial<DeckStatus> = {}): DeckStatus {
  return {
    v: 2,
    type: 'deckStatus',
    seq: 0,
    sim: true,
    camera: 'held',
    following: { callsign: 'BAW31A', aircraftType: 'A35K', distanceNm: 1.2, found: true, phase: 'stand' },
    autoZoom: 'off',
    zoom: 3.1,
    label: 'on',
    labelLook: 'auto',
    labelStyle: 'card',
    cinematic: true,
    moved: false,
    airport: 'EGLL',
    at: { icao: 'EGLL', name: 'tower' },
    views: views.map((name, i) => ({ icao: 'EGLL', name, headingDeg: i * 40 })),
    nearby: aircraft.map((callsign, i) => ({ callsign, aircraftType: 'A20N', distanceNm: 0.4 + i / 2, headingDeg: i * 40, phase: (['stand', 'taxi', 'departing', 'approach', 'flying'] as const)[i % 5] })),
    ...change,
  } as DeckStatus;
}

export const keysOf = (rows: Layout['keys']): Key[] =>
  rows.flatMap((row, r) => row.map((key: KeyId, column) => ({ id: `${column},${r}`, key, row: r, column })));
