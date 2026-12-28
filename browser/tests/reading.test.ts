import assert from 'node:assert/strict';
import { test } from 'node:test';
import { JSDOM } from 'jsdom';
import { callsignIn, read } from '../src/reading';
import { builtIn } from '../src/sites';

const radar = builtIn[0]!;
const page = (html: string): Document => new JSDOM(html).window.document;
const isVisible = (element: Element): boolean => !element.hasAttribute('hidden');
const panel = (title: string, attributes = ''): string =>
  `<div class="map-popup"><div class="info-popup pilot" ${attributes}><div class="pilot-header_title"> ${title} </div></div></div>`;

test('the open panel names the aircraft', () =>
  assert.deepEqual(read(page(panel('BAW31A')), radar, isVisible), { state: 'ok', callsign: 'BAW31A' }));
test('no panel is no aircraft', () =>
  assert.deepEqual(read(page('<div class="map-popup"></div>'), radar, isVisible), { state: 'ok', callsign: null }));
test("an airport's panel is no aircraft", () =>
  assert.deepEqual(read(page('<div class="map-popup"><div class="info-popup airport">EGLL</div></div>'), radar, isVisible), {
    state: 'ok',
    callsign: null,
  }));
test('a hidden panel is no aircraft', () =>
  assert.deepEqual(read(page(panel('BAW31A', 'hidden')), radar, isVisible), { state: 'ok', callsign: null }));
test('the newest of two panels counts', () =>
  assert.deepEqual(read(page(panel('BAW31A') + panel('EZY41PR')), radar, isVisible), { state: 'ok', callsign: 'EZY41PR' }));
test('a panel without a callsign is broken', () =>
  assert.deepEqual(read(page(panel('')), radar, isVisible), { state: 'broken' }));
test('a panel whose markup changed is broken', () =>
  assert.deepEqual(read(page('<div class="map-popup"><div class="info-popup pilot">BAW31A</div></div>'), radar, isVisible), {
    state: 'broken',
  }));
test('a panel that is itself the callsign is read', () =>
  assert.deepEqual(read(page('<b class="cs">BAW31A</b>'), { ...radar, panel: '.cs', callsign: '.cs' }, isVisible), {
    state: 'ok',
    callsign: 'BAW31A',
  }));

test('a callsign is upper-cased without spaces or hyphens', () => assert.equal(callsignIn('g-ab cd', ''), 'GABCD'));
test('prose is not a callsign', () => assert.equal(callsignIn('British Airways 31', ''), null));
test("a pattern's group picks the callsign out", () =>
  assert.equal(callsignIn('British Airways 31 (BAW31A)', '\\((\\w+)\\)'), 'BAW31A'));
test('a pattern without a group gives all it matches', () => assert.equal(callsignIn('BAW31A / A320', '^\\w+'), 'BAW31A'));
test('a pattern that matches nothing gives no callsign', () => assert.equal(callsignIn('BAW31A', '\\((\\w+)\\)'), null));
