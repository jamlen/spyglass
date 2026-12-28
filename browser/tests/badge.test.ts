import assert from 'node:assert/strict';
import { test } from 'node:test';
import { badge } from '../src/badge';

const baw = { state: 'ok', callsign: 'BAW31A' } as const;
const tracking = { tracking: 'BAW31A', reason: null };

test('switched off, the badge is empty', () => assert.equal(badge(false, 'Radar', baw, tracking, '').text, ''));
test('tracking, the badge names the aircraft', () =>
  assert.equal(badge(true, 'Radar', baw, tracking, 'Looking').title, 'Spyglass: tracking BAW31A'));
test('without Spyglass, the badge says why', () =>
  assert.match(badge(true, 'Radar', baw, null, 'Looking').title, /Looking$/));
test('a page that cannot be read is named', () =>
  assert.match(badge(true, 'Radar', { state: 'broken' }, tracking, 'Looking').title, /Can't read the aircraft on Radar/));
test('nothing selected is said', () =>
  assert.match(badge(true, 'Radar', { state: 'ok', callsign: null }, tracking, 'Looking').title, /No aircraft is selected$/));
test("Spyglass's reason is shown", () =>
  assert.match(badge(true, 'Radar', baw, { tracking: null, reason: "BAW31A isn't in MSFS" }, 'Looking').title, /BAW31A isn't in MSFS$/));
test('the aircraft tracked before is not taken for the one just selected', () =>
  assert.equal(badge(true, 'Radar', { state: 'ok', callsign: 'EZY41PR' }, tracking, 'Looking').text, 'on'));
test('switched off, the menu says so', () =>
  assert.equal(badge(false, 'Radar', baw, tracking, '').line, 'Tracking is off'));
test('switched off without Spyglass, the menu says why nothing can be chosen', () =>
  assert.equal(badge(false, 'Radar', baw, null, 'Looking').line, 'Looking'));
