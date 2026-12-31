import assert from 'node:assert/strict';
import { test } from 'node:test';
import { fromCamera, nearest, readRanges, placeTags } from '../src/map';

test('four ranges are taken in any order, and nothing else is', () => {
  assert.deepEqual(readRanges(['10', '0.5', ' 3 ', '2,5']), [0.5, 2.5, 3, 10]);
  for (const typed of [['1', '3', '3', '10'], ['1', '3', '', '10'], ['0.4', '3', '5', '10'], ['1', '3', '5', '41'], ['1', '3', 'x', '10']])
    assert.equal(readRanges(typed), undefined);
});
test('a range that was taken away gives way to the nearest', () => {
  assert.equal(nearest([1, 4, 8, 20], 5), 4);
  assert.equal(nearest([1, 5, 8, 20], 5), 5);
});
test('a view is where it is from the camera', () => {
  const near = (point: { x: number; y: number }, x: number, y: number) => assert.ok(Math.hypot(point.x - x, point.y - y) < 0.01, JSON.stringify(point));
  near(fromCamera({ latDeg: 60, lonDeg: 10 }, { latDeg: 60.05, lonDeg: 10.1 }), 3, 3);
  near(fromCamera({ latDeg: 0, lonDeg: 179.99 }, { latDeg: 0, lonDeg: -179.99 }), 1.2, 0);
});
test('callsigns keep clear of each other, and one with no room is left out', () => {
  const mark = (callsign: string, x: number, y: number) => ({ callsign, spot: { x, y } });
  const half = { x: 200, y: 200 };
  const marks = [mark('BAW178', 0, 0), mark('EIN15K', 30, 5), mark('DLH9', 0, 190), mark('UAE4', 190, 0)];
  assert.deepEqual([...placeTags(marks, [], half)], [['BAW178', 'below'], ['EIN15K', 'right'], ['DLH9', 'below'], ['UAE4', 'left']]);
  const everywhere = [{ x: 0, y: 0, halfX: 200, halfY: 200 }];
  assert.equal(placeTags(marks, everywhere, half).size, 0);
  // The followed one's is always there, where it covers the least, and the next keeps clear of it.
  const below = [{ x: 0, y: -18, halfX: 5, halfY: 5 }, { x: 0, y: -18, halfX: 5, halfY: 5 }];
  const around = [...below, { x: 40, y: 0, halfX: 5, halfY: 5 }, { x: -40, y: 0, halfX: 5, halfY: 5 }, ...below.map((box) => ({ ...box, y: 18 }))];
  assert.deepEqual([...placeTags([{ ...marks[0]!, always: true }, mark('DLH9', 40, 18)], around, half)], [['BAW178', 'right'], ['DLH9', 'right']]);
  assert.deepEqual([...placeTags([{ ...marks[0]!, was: 'above' }], [], half)], [['BAW178', 'above']]);
});
