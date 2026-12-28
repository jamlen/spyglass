import assert from 'node:assert/strict';
import { test } from 'node:test';
import type { Reading } from '../src/reading';
import { focus, heard, left, noTabs, selection, type TabReading, type Tabs } from '../src/selection';

const on = (callsign: string | null): TabReading => ({
  siteId: 'r',
  siteName: 'Radar',
  reading: { state: 'ok', callsign },
});
const broken: TabReading = { siteId: 'r', siteName: 'Radar', reading: { state: 'broken' } };
const after = (...steps: [number, TabReading][]): Tabs => steps.reduce((tabs, [id, now]) => heard(tabs, id, now), noTabs);
const selected = (tabs: Tabs): Reading => selection(tabs).reading;
const is = (callsign: string | null): Reading => ({ state: 'ok', callsign });

test('nothing is selected before any tab is read', () => assert.deepEqual(selection(noTabs), { site: null, reading: is(null) }));
test("a tab's aircraft is selected", () => assert.deepEqual(selected(after([1, on('BAW31A')])), is('BAW31A')));
test('the last tab to select an aircraft counts', () =>
  assert.deepEqual(selected(after([1, on('BAW31A')], [2, on('EZY41PR')])), is('EZY41PR')));
test('opening a second tab with nothing selected changes nothing', () =>
  assert.deepEqual(selected(after([1, on('BAW31A')], [2, on(null)])), is('BAW31A')));
test('a tab repeating itself does not take over', () =>
  assert.deepEqual(selected(after([1, on('BAW31A')], [2, on('EZY41PR')], [1, on('BAW31A')])), is('EZY41PR')));
test('closing the panel selects none', () => assert.deepEqual(selected(after([1, on('BAW31A')], [1, on(null)])), is(null)));
test('closing the tab selects none', () => assert.deepEqual(selected(left(after([1, on('BAW31A')]), 1)), is(null)));
test('closing another tab changes nothing', () =>
  assert.deepEqual(selected(left(after([2, on(null)], [1, on('BAW31A')]), 2)), is('BAW31A')));
test("a tab that can't be read is reported", () => assert.deepEqual(selected(after([1, broken])), { state: 'broken' }));
test('switching on from a tab takes its aircraft', () =>
  assert.deepEqual(selected(focus(after([1, on('BAW31A')], [2, on('EZY41PR')]), 1)), is('BAW31A')));
test('switching on from a tab that is not read changes nothing', () =>
  assert.deepEqual(selected(focus(after([1, on('BAW31A')]), 9)), is('BAW31A')));
