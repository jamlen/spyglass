import assert from 'node:assert/strict';
import { test } from 'node:test';
import { allSites, builtIn, check, enabledSites, isOn, parseHost, parseSettings, type Site } from '../src/sites';

const example: Site = {
  id: 'a1',
  name: 'Example',
  host: 'map.example.com',
  panel: '.panel',
  callsign: '.callsign',
  pattern: '',
};
const anySelector = () => true;

for (const [typed, host] of [
  ['https://map.example.com/flights?x=1', 'map.example.com'],
  ['map.example.com', 'map.example.com'],
  [' HTTPS://Map.Example.com/ ', 'map.example.com'],
  ['*.example.com', '*.example.com'],
  ['https://*.example.com/map', '*.example.com'],
  ['http://example.com', null],
  ['chrome://extensions', null],
  ['https://example.com:8443', null],
  ['*.com', null],
  ['localhost', null],
  ['*', null],
  ['', null],
] as const) {
  test(`the host in "${typed}" is ${host}`, () => assert.equal(parseHost(typed), host));
}

test('a site is only on its own host', () => assert.equal(isOn(example, 'evil-map.example.com'), false));
test('a wildcard site is on a subdomain', () => assert.equal(isOn({ host: '*.example.com' }, 'a.example.com'), true));
test('a wildcard site is on the domain itself', () => assert.equal(isOn({ host: '*.example.com' }, 'example.com'), true));
test('a wildcard site is not on a lookalike', () => assert.equal(isOn({ host: '*.example.com' }, 'badexample.com'), false));

test('the built-in site is on by default', () =>
  assert.deepEqual(enabledSites({ sites: [], off: [] }).map((site) => site.id), ['vatsim-radar']));

test('a site switched off is not read', () =>
  assert.deepEqual(enabledSites({ sites: [example], off: ['vatsim-radar'] }), [example]));

test('an edited built-in site replaces the default', () => {
  const edited = { ...builtIn[0]!, panel: '.new-panel' };
  assert.deepEqual(allSites({ sites: [example, edited], off: [] }), [edited, example]);
});

test('a complete site has no problems', () => assert.deepEqual(check(example, builtIn, anySelector), {}));
test('a site without a name is refused', () =>
  assert.deepEqual(Object.keys(check({ ...example, name: '' }, [], anySelector)), ['name']));
test('a site another one covers is refused', () =>
  assert.equal(
    check(example, [{ ...example, id: 'b', name: 'All', host: '*.example.com' }], anySelector).host,
    'All already covers this address',
  ));
test('a bad selector is refused', () =>
  assert.deepEqual(Object.keys(check(example, [], (css) => css !== '.panel')), ['panel']));
test('a bad regular expression is refused', () =>
  assert.deepEqual(Object.keys(check({ ...example, pattern: '(' }, [], anySelector)), ['pattern']));

test('settings that are not there are empty', () => assert.deepEqual(parseSettings({}), { sites: [], off: [] }));
test('a stored site missing a field is left out', () =>
  assert.deepEqual(parseSettings({ sites: [{ id: 'x' }, example], off: [1, 'a1'] }), { sites: [example], off: ['a1'] }));
