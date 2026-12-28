import assert from 'node:assert/strict';
import { test } from 'node:test';
import { ahead, askFor, shapes, type Marks, type Placed } from '../src/marks';

const view = (name: string) => ({ icao: 'EGLL', name, latDeg: 51.47, lonDeg: -0.46, headingDeg: 90 });
const cameraAt = { latDeg: 51.47, lonDeg: -0.46, headingDeg: 90, following: 'BAW31A' };
const marks = (extra: Partial<Marks> = {}): Marks => ({ cameraAt, views: [view('tower')], at: null, ...extra });
// Each mark's place, then the point a kilometre ahead of it, `px` to its right.
const placed = (px: number, extra: Partial<Placed> = {}): Placed => ({
  points: [[100, 100], [100 + px, 100], [200, 100], [200 + px, 100]],
  aircraft: null,
  ...extra,
});

test('the point ahead is a kilometre along the heading', () => {
  const [lon, lat] = ahead(cameraAt);
  assert.ok(Math.abs(lat - 51.47) < 1e-9 && Math.abs(lon - (-0.46 + 0.014438)) < 1e-5);
});
test('nothing is asked without anything to draw', () => {
  assert.equal(askFor(null), null);
  assert.equal(askFor(marks({ cameraAt: null, views: [] })), null);
});
test('the camera is asked for first, with the aircraft it follows', () => {
  const ask = askFor(marks());
  assert.equal(ask?.points.length, 4);
  assert.equal(ask?.callsign, 'BAW31A');
});
test("the camera's line goes to the aircraft followed", () => {
  const camera = shapes(marks(), placed(50, { aircraft: [500, 300] })).at(-1);
  assert.deepEqual([camera?.kind, camera?.to, camera?.toAircraft], ['camera', [500, 300], true]);
});
test("without that aircraft on the map, the line goes along the camera's heading", () => {
  const camera = shapes(marks(), placed(50)).at(-1);
  assert.deepEqual([camera?.to, camera?.toAircraft], [[140, 100], false]);
});
test('a saved view has its name close in', () => assert.equal(shapes(marks(), placed(50))[0]?.text, 'tower'));
test('a saved view has no name farther out', () => assert.equal(shapes(marks(), placed(10))[0]?.text, ''));
test('far out only the camera is drawn', () =>
  assert.deepEqual(shapes(marks(), placed(2)).map((shape) => shape.kind), ['camera']));
test('the view the camera is at stands out', () =>
  assert.equal(shapes(marks({ at: { icao: 'EGLL', name: 'tower' } }), placed(50))[0]?.kind, 'active'));
test('a mark the map cannot place is left out', () =>
  assert.deepEqual(shapes(marks(), { points: [null, null, [1, 1], [60, 1]], aircraft: null }).map((s) => s.kind), ['view']));
