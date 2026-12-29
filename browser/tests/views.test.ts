import assert from 'node:assert/strict';
import { test } from 'node:test';
import { keyOf, listViews, toSave, viewOf } from '../src/views';

const apron = { icao: 'EGLL', name: 'apron-2' };

test('a view comes back from its key', () => assert.deepEqual(viewOf(keyOf(apron)), apron));
test('what is typed is tidied into a view', () =>
  assert.deepEqual(toSave(' egll ', ' North  Tower '), { icao: 'EGLL', name: 'north-tower' }));
test('an airport that is not four letters is refused', () => assert.match(String(toSave('EG1', 'tower')), /four letters/));
test('a view without a name is refused', () => assert.match(String(toSave('EGLL', ' ')), /a name/));
test('a name Spyglass cannot save is refused', () => assert.match(String(toSave('EGLL', 'tower!')), /Use only/));
test('a name that is too long is refused', () => assert.match(String(toSave('EGLL', 'x'.repeat(33))), /32/));

const saved = (icao: string, name: string, latDeg: number, lonDeg: number) => ({ icao, name, latDeg, lonDeg, headingDeg: 0 });
const views = [
  saved('KATL', 'tower', 33.64, -84.43),
  saved('EGNT', 'tower', 55.04, -1.69),
  saved('EGLL', 'tower', 51.4718, -0.4654),
  saved('EGSS', 'tower', 51.885, 0.235),
  saved('EGLL', 'spotter-27l', 51.465, -0.43),
];
const camera = (latDeg: number, lonDeg: number) => ({ latDeg, lonDeg, headingDeg: 0, following: null });
const names = (cameraAt: ReturnType<typeof camera> | null, airport: string | null) => {
  const { here, others, ...rest } = listViews({ views, cameraAt, airport });
  return { ...rest, here: here.map(keyOf), others: others.map(keyOf) };
};
const atHeathrow = {
  airport: 'EGLL',
  here: ['EGLL tower', 'EGLL spotter-27l'],
  others: ['EGSS tower', 'EGNT tower', 'KATL tower'],
};

test("the camera's airport is listed first, then the others by distance", () =>
  assert.deepEqual(names(camera(51.465, -0.43), null), atHeathrow));
test('where the camera is wins over the airport last named', () =>
  assert.deepEqual(names(camera(51.465, -0.43), 'KATL'), atHeathrow));
test("with the camera not held, Spyglass's airport is the current one", () => assert.deepEqual(names(null, 'EGLL'), atHeathrow));
test('away from every saved view, all are sorted by distance with no current airport', () =>
  assert.deepEqual(names(camera(53.35, -2.27), 'EGLL'), {
    airport: null,
    here: [],
    others: ['EGNT tower', 'EGSS tower', 'EGLL tower', 'EGLL spotter-27l', 'KATL tower'],
  }));
test("with nothing to measure from, Spyglass's order stays", () =>
  assert.deepEqual(names(null, 'EGCC'), { airport: null, here: [], others: views.map(keyOf) }));
test('distance is right across the date line', () => {
  const pacific = [saved('PHNL', 'tower', 21.3, -157.9), saved('NFFN', 'tower', -17.7, 177.4)];
  const { others } = listViews({ views: pacific, cameraAt: camera(-13.8, -172), airport: null });
  assert.deepEqual(others.map(keyOf), ['NFFN tower', 'PHNL tower']);
});
