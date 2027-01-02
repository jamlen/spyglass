import assert from 'node:assert/strict';
import { test } from 'node:test';
import { headline, height, isAlert, links, note, noPlanes, viewName } from '../src/words';
import { following, state } from './state';

test('the headline says what the camera is on', () => {
  assert.deepEqual(headline(state({ following: following() })), {
    title: 'BAW178',
    detail: 'B77W from KJFK to EGLL, at 700 ft, 1.9 NM from tower',
    brief: 'B77W, 700 ft, 1.9 NM',
  });
  assert.equal(headline(state()).title, 'EGLL tower');
  assert.equal(headline(state({ at: null })).title, 'Looking around EGLL');
  assert.equal(headline(state({ at: null, airport: null })).title, 'Looking around');
});
test('what isn’t known of the aircraft is left out', () => {
  const unknown = following({ aircraftType: null, origin: null, destination: null, altitudeFt: null, distanceNm: null, phase: null });
  assert.equal(headline(state({ following: unknown })).detail, '');
  assert.equal(headline(state({ following: following({ phase: 'taxi' }) })).brief, 'B77W, taxiing, 1.9 NM');
  assert.equal(headline(state({ following: following({ destination: null, phase: 'taxi' }) })).detail, 'B77W from KJFK, on the ground, 1.9 NM from tower');
  assert.match(headline(state({ following: following({ found: false }) })).detail, /^Looking for it in MSFS/);
});
test('the headline says who has the camera when Spyglass doesn’t', () => {
  assert.equal(headline(state({ sim: null })).title, 'Start a flight in your sim');
  assert.equal(headline(state({ camera: 'asking', sim: 'xplane' })).title, 'Asking X-Plane for the camera');
  assert.equal(headline(state({ camera: 'free' })).title, 'MSFS has the camera');
  assert.deepEqual(headline(state({ camera: 'free', lost: 'you changed view in MSFS', following: following() })), {
    title: 'You changed view in MSFS',
    detail: 'So Spyglass let go of the camera. It was following BAW178.',
  });
});
test('a height is in feet, or on the ground', () => {
  assert.equal(height(12300, 'flying'), '12,300 ft');
  assert.equal(height(100, 'departing'), 'ground');
  assert.equal(height(null, null), '');
});
test('it says what is connected, and why the list is empty', () => {
  assert.equal(links(state({ euroScope: true })), 'Connected to MSFS and EuroScope');
  assert.equal(links(state({ sim: null })), 'Not connected yet');
  assert.match(noPlanes(state()), /^None/);
  assert.match(noPlanes(state({ camera: 'free' })), /once Spyglass has the camera/);
});
test('a typed name becomes one Spyglass takes', () => {
  assert.equal(viewName('  T5 Apron! '), 't5-apron');
  assert.equal(viewName('…'), '');
  assert.equal(viewName('x'.repeat(40)).length, 32);
});
test('an answer is a sentence, without a saved view’s numbers', () => {
  assert.equal(note(['saved EGLL tower: 51.47, -0.46, 115 m']), 'Saved EGLL tower.');
  assert.equal(note(['no view x at EGLL: position list EGLL lists them']), 'No view x at EGLL: position list EGLL lists them.');
  assert.equal(note([]), '');
});
test('only what went wrong is an alert', () => {
  for (const line of ['camera lost: you changed view in MSFS', 'no aircraft BAW1 in MSFS: the camera keeps its aim', '[APP-VIEWS-FULL] can’t save'])
    assert.ok(isAlert(line), line);
  for (const line of ['no target: the camera rests at its view', 'camera held', 'labels off']) assert.ok(!isAlert(line), line);
});
