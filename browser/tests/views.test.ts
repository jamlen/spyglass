import assert from 'node:assert/strict';
import { test } from 'node:test';
import { keyOf, toSave, viewOf } from '../src/views';

const apron = { icao: 'EGLL', name: 'apron-2' };

test('a view comes back from its key', () => assert.deepEqual(viewOf(keyOf(apron)), apron));
test('what is typed is tidied into a view', () =>
  assert.deepEqual(toSave(' egll ', ' North  Tower '), { icao: 'EGLL', name: 'north-tower' }));
test('an airport that is not four letters is refused', () => assert.match(String(toSave('EG1', 'tower')), /four letters/));
test('a view without a name is refused', () => assert.match(String(toSave('EGLL', ' ')), /a name/));
test('a name Spyglass cannot save is refused', () => assert.match(String(toSave('EGLL', 'tower!')), /Use only/));
test('a name that is too long is refused', () => assert.match(String(toSave('EGLL', 'x'.repeat(33))), /32/));
