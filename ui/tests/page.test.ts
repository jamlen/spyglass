import assert from 'node:assert/strict';
import { test } from 'node:test';
import { JSDOM } from 'jsdom';
import type { UIMap, UIState, UITheme } from '../../protocol/generated/ui/messages';
import html from '../src/index.html';
import { openPage } from '../src/page';
import { aircraft, following, state, view } from './state';

function open(first: Partial<UIState> = {}) {
  const { document, Event } = new JSDOM(html).window;
  const asked: string[] = [];
  const maps: UIMap[] = [];
  const themes: UITheme[] = [];
  const frames: string[] = [];
  const systemDark = Object.assign(new EventTarget(), { matches: false });
  const page = openPage(document, { ask: (command) => asked.push(command), setMap: (map) => maps.push(map), setTheme: (theme) => themes.push(theme), systemDark, colourFrame: (theme, dark) => frames.push(`${theme} ${dark}`) });
  const $ = <T extends HTMLElement>(selector: string) => document.querySelector<T>(selector)!;
  const show = (extra: Partial<UIState>) => page.received(state(extra));
  show(first);
  return {
    asked, maps, themes, frames, systemDark, document, show, $,
    log: (fresh: boolean, ...texts: string[]) => page.received({ v: 2, type: 'uiLog', fresh, lines: texts.map((text) => ({ at: 0, text })) }),
    named: (text: string) => [...document.querySelectorAll<HTMLElement>('button:not(.plane)')].filter((b) => b.textContent === text)[0]!,
    type: (selector: string, text: string) => { $<HTMLInputElement>(selector).value = text; },
    fire: (selector: string, type: string) => $(selector).dispatchEvent(new Event(type, { bubbles: true, cancelable: true })),
    texts: (selector: string) => [...document.querySelectorAll(selector)].map((e) => e.textContent),
  };
}

test('the camera’s button asks for what it says', () => {
  const p = open({ camera: 'free', lost: 'you changed view in MSFS' });
  assert.equal(p.$('#hold').textContent, 'Take it back');
  p.$('#hold').click();
  p.show({});
  p.$('#hold').click();
  p.show({ sim: null });
  p.$('#hold').click(); // disabled
  assert.deepEqual(p.asked, ['acquire', 'release']);
});
test('a click on an aircraft follows it, and another stops', () => {
  const nearby = [aircraft('BAW178'), aircraft('EIN15K')];
  const p = open({ nearby });
  p.named('BAW178').click();
  p.show({ nearby, following: following() });
  assert.equal(p.document.querySelectorAll('tbody [aria-current]').length, 1);
  p.named('BAW178').click();
  p.$('#stop').click();
  assert.deepEqual(p.asked, ['track BAW178', 'none', 'none']);
});
test('the list keeps its rows as it changes, nearest first', () => {
  const p = open({ nearby: [aircraft('A'), aircraft('B')] });
  const row = p.named('B');
  p.show({ nearby: [aircraft('B', { distanceNm: 0.4 }), aircraft('C'), aircraft('A')] });
  assert.equal(p.named('B'), row);
  assert.deepEqual(p.texts('#moving button'), ['B', 'C', 'A']);
  assert.deepEqual([...row.closest('tr')!.children].slice(2).map((c) => c.textContent), ['A320', 'EGLL', 'EIDW', 'Flying', '0.4 NM']);
  p.show({ nearby: [aircraft('B', { phase: 'stand' }), aircraft('C', { phase: null }), aircraft('A')] });
  assert.deepEqual(p.texts('tr[data-key] .phase'), ['', 'Flying', 'On stand']);
  p.show({});
  assert.ok(p.$('#planes').hidden && !p.$('#no-planes').hidden);
});
test('the aircraft on stand are folded away, but not the followed one', () => {
  const nearby = [aircraft('EIN15K'), aircraft('BAW178', { phase: 'stand' }), aircraft('DLH9', { phase: 'stand' }), aircraft('UAE4', { phase: 'stand' })];
  const p = open({ nearby, following: following() });
  assert.deepEqual(p.texts('#moving button'), ['EIN15K', 'BAW178']);
  assert.equal(p.$('#stand-count').textContent, '2 aircraft');
  assert.ok(p.$('#stand').hidden);
  p.$('#stand-toggle').click();
  p.show({ nearby });
  assert.ok(!p.$('#stand').hidden);
  assert.deepEqual(p.texts('#stand button'), ['BAW178', 'DLH9', 'UAE4']);
  p.show({ nearby: [aircraft('EIN15K')] });
  assert.ok(p.$('#stand-row').hidden);
  assert.deepEqual(p.asked, []);
});
test('the order rests while a row has the focus', () => {
  const p = open({ nearby: [aircraft('A'), aircraft('B')] });
  p.named('A').focus();
  p.show({ nearby: [aircraft('B'), aircraft('A')] });
  assert.deepEqual(p.texts('#moving button'), ['A', 'B']);
});
test('centre shows only once the aircraft is moved off it', () => {
  const p = open({ following: following() });
  assert.ok(p.$('#centre').hidden);
  p.show({ following: following(), moved: true });
  p.$('#centre').click();
  assert.deepEqual(p.asked, ['reset']);
});
test('the views are those of the airport picked, until the camera goes to another', () => {
  const p = open();
  assert.deepEqual(p.texts('.go'), ['tower', 't5-apron']);
  p.type('#airport', 'EGKK');
  p.fire('#airport', 'change');
  assert.deepEqual(p.texts('.go'), ['pier']);
  p.show({ theme: 'dark' });
  assert.deepEqual(p.texts('.go'), ['pier']);
  p.named('pier').click();
  p.show({ airport: 'EGKK', at: { icao: 'EGKK', name: 'pier' } });
  p.show({});
  assert.deepEqual(p.texts('.go'), ['tower', 't5-apron']);
  assert.deepEqual(p.asked, ['position load EGKK pier']);
});
test('a view is saved at the airport shown, or at the first one typed', () => {
  const p = open();
  p.type('#view-name', 'T4 Roof');
  p.fire('#save', 'submit');
  p.show({ views: [], airport: null, at: null });
  assert.ok(p.$('#airport').hidden && !p.$('#icao').hidden);
  p.type('#view-name', 'tower');
  p.fire('#save', 'submit');
  assert.match(p.$('#views-note').textContent!, /four letters/);
  p.type('#icao', 'egph');
  p.fire('#save', 'submit');
  p.show({ views: [view('EGPH', 'tower', true)], airport: null, at: null });
  assert.deepEqual(p.texts('.go'), ['tower']);
  assert.deepEqual(p.asked, ['position save EGLL t4-roof', 'position save EGPH tower']);
});
test('a view deleted can be brought back', () => {
  const p = open();
  p.named('Delete').click();
  p.show({ answer: { id: 1, lines: ['removed EGLL tower'] } });
  assert.equal(p.$('#views-note').textContent, 'Removed EGLL tower.');
  p.$('#undo').click();
  assert.ok(p.$('#undo').hidden);
  p.show({ answer: { id: 2, lines: ['brought back EGLL tower'] } });
  assert.equal(p.$('#views-note').textContent, 'Brought back EGLL tower.');
  assert.ok(p.$('#undo').hidden);
  assert.deepEqual(p.asked, ['position delete EGLL tower', 'position undo']);
});
test('a view renamed keeps its place, even under the mouse', () => {
  const p = open();
  const input = () => p.$<HTMLInputElement>('.view input');
  p.named('Rename').click();
  assert.equal(input().value, 'tower');
  input().value = 'T5 Apron';
  p.fire('.view form', 'submit');
  p.show({ answer: { id: 1, lines: ['there is already a view t5-apron at EGLL'] } });
  assert.equal(p.$('#views-note').textContent, 'There is already a view t5-apron at EGLL.');
  assert.equal(input().value, 'T5 Apron');
  input().value = 'Old Cab';
  p.fire('.view form', 'submit');
  p.show({ views: [view('EGLL', 'old-cab', true), view('EGLL', 't5-apron')], answer: { id: 2, lines: ['renamed EGLL tower to old-cab'] } });
  assert.deepEqual(p.texts('.go'), ['old-cab', 't5-apron']);
  assert.equal(input(), null);
  assert.equal(p.document.activeElement!.getAttribute('aria-label'), 'Rename EGLL old-cab');
  assert.equal(p.$('#views-note').textContent, 'Renamed EGLL tower to old-cab.');
  assert.deepEqual(p.asked, ['position rename EGLL tower t5-apron', 'position rename EGLL tower old-cab']);
});
test('a view isn’t listed twice after a rename to a name in use', () => {
  const p = open();
  p.named('Rename').click();
  p.type('.view input', 't5-apron');
  p.fire('.view form', 'submit');
  p.show({ answer: { id: 1, lines: ['there is already a view t5-apron at EGLL'] } });
  p.show({ views: [view('EGLL', 't5-apron', true)] });
  assert.deepEqual(p.texts('.go'), ['t5-apron']);
});
test('a view keeps its name when renaming it is cancelled, or the name isn’t changed', () => {
  const p = open();
  p.named('Rename').click();
  p.named('Cancel').click();
  p.named('Rename').click();
  p.fire('.view form', 'submit');
  assert.equal(p.$('.view form'), null);
  p.named('Rename').click();
  p.type('.view input', '…');
  p.fire('.view form', 'submit');
  assert.match(p.$('#views-note').textContent!, /Type a name/);
  assert.deepEqual(p.asked, []);
});
test('an answer to an earlier request isn’t shown', () => {
  const p = open();
  p.named('Delete').click();
  p.$('#stop').click();
  p.show({ answer: { id: 1, lines: ['removed EGLL tower'] } });
  assert.equal(p.$('#views-note').textContent, '');
});
test('a setting is marked once Spyglass says so, and its menu closes', () => {
  const p = open();
  const [zoom] = p.document.querySelectorAll<HTMLElement>('.setting');
  zoom!.querySelector<HTMLElement>('.open')!.click();
  assert.ok(zoom!.classList.contains('opened'));
  const closeUp = zoom!.querySelectorAll<HTMLElement>('.choice')[2]!;
  closeUp.click();
  assert.ok(!zoom!.classList.contains('opened'));
  assert.equal(closeUp.getAttribute('aria-pressed'), 'false');
  p.show({ autoZoom: 'spotter' });
  assert.equal(closeUp.getAttribute('aria-pressed'), 'true');
  assert.equal(zoom!.querySelector('b')!.textContent, 'Close up');
  assert.deepEqual(p.asked, ['autozoom spotter']);
});
test('auto-zoom offers off, wide and close up, and wide is lit while Spyglass has it on', () => {
  const p = open();
  const [zoom] = p.document.querySelectorAll<HTMLElement>('.setting');
  const choices = [...zoom!.querySelectorAll<HTMLElement>('.choice')];
  p.show({ autoZoom: 'on' });
  assert.deepEqual(choices.map((c) => [c.lastChild!.firstChild!.textContent, c.getAttribute('aria-pressed')]), [['Off', 'false'], ['Wide', 'true'], ['Close up', 'false']]);
  choices[1]!.click();
  assert.deepEqual(p.asked, ['autozoom wide']);
});
test('a number typed is kept to what Spyglass takes', () => {
  const p = open();
  const [range, speed] = p.document.querySelectorAll<HTMLInputElement>('.amount input');
  const change = (input: HTMLInputElement, value: string) => {
    input.value = value;
    input.dispatchEvent(new (p.document.defaultView!.Event)('change'));
  };
  change(range!, '99');
  change(speed!, '45');
  change(range!, '');
  assert.equal(range!.value, '5');
  assert.deepEqual(p.asked, ['range 20', 'cinematic 45']);
  p.show({ cinematic: false });
  assert.ok(speed!.closest('label')!.hidden);
});
test('why only the followed aircraft has a label is said', () => {
  const p = open({ labelNote: 'the label panel is closed' });
  assert.equal(p.$('#settings-note').hidden, false);
  p.show({});
  assert.ok(p.$('#settings-note').hidden);
});
test('the colours are as chosen, or as the computer is set', () => {
  const p = open();
  const isDark = () => p.document.documentElement.classList.contains('dark');
  const setTo = (dark: boolean) => { p.systemDark.matches = dark; p.systemDark.dispatchEvent(new Event('change')); };
  assert.deepEqual(p.texts('#theme .choice'), ['Light', 'Dark', 'System']);
  p.$('#theme .open').click();
  p.$('#theme .choice:nth-child(2)').click();
  assert.deepEqual(p.themes, ['dark']);
  assert.ok(!p.$('#theme').classList.contains('opened') && !isDark()); // until Spyglass says so
  p.show({ theme: 'dark' });
  assert.ok(isDark());
  assert.equal(p.$('#theme .open').title, 'Colours: dark');
  p.show({ theme: 'light' });
  setTo(true);
  assert.ok(!isDark());
  p.show({ theme: 'system' });
  assert.ok(isDark());
  setTo(false);
  assert.ok(!isDark());
  assert.deepEqual(p.frames, ['system false', 'light false', 'dark true', 'light false', 'system true', 'system false']);
});
test('the log shows its lines as text, starts again when told, and is hidden at first', () => {
  const p = open();
  assert.ok(p.$('#log').hidden);
  p.log(true, 'old');
  p.log(true, '<b>one</b>');
  p.log(false, 'camera lost: you changed view in MSFS');
  p.$('#log-toggle').click();
  assert.ok(!p.$('#log').hidden);
  assert.deepEqual(p.texts('#lines span'), ['camera lost: you changed view in MSFS', '<b>one</b>']);
  assert.ok(p.$('#lines').firstElementChild!.classList.contains('alert'));
});
const cameraAt = { latDeg: 51.47, lonDeg: -0.46, headingDeg: 90, widthDeg: 60 };
test('the beam turns with the camera and narrows as it zooms in', () => {
  const p = open({ cameraAt });
  assert.equal(p.$('.aim').getAttribute('transform'), 'rotate(90)');
  assert.match(p.$('.beam').getAttribute('d')!, /^M0 0L-550\.0 -952\.6A/);
  p.show({ cameraAt: { ...cameraAt, headingDeg: 292, widthDeg: 4 } });
  assert.equal(p.$('.aim').getAttribute('transform'), 'rotate(292)');
  assert.match(p.$('.beam').getAttribute('d')!, /^M0 0L-38\.4 -1099\.3A/);
});
test('the map shows the aircraft and views on it, and a click asks for them', () => {
  const nearby = [aircraft('BAW178', { bearingDeg: 0, distanceNm: 9 }), aircraft('EIN15K'), aircraft('FAR1', { distanceNm: 9 }), aircraft('DLH9', { phase: 'stand', distanceNm: 1 })];
  const views = [view('EGLL', 'tower'), { ...view('EGLL', 'north'), latDeg: 51.49 }, view('EGLL', 'beside'), { ...view('EGKK', 'pier'), latDeg: 51.15 }];
  const p = open({ cameraAt, nearby, views, following: following() });
  assert.deepEqual(p.texts('.plane:not(.untagged) span'), ['BAW178', 'EIN15K']); // the followed one at the edge, and no parked one
  assert.equal(p.document.querySelectorAll('.plane').length, 2);
  assert.equal(p.$('.plane[aria-current]').style.transform, 'translate(0px, -190px)');
  p.$('.plane[aria-current]').click();
  p.$('.plane:nth-child(2)').click();
  p.$('.spot').click();
  assert.equal(p.document.querySelectorAll('.spot').length, 1);
  assert.deepEqual(p.asked, ['none', 'track EIN15K', 'position load EGLL north']);
  p.show({ cameraAt, nearby, following: following(), map: { shown: true, rangesNm: [1, 3, 5, 10], rangeNm: 10 } });
  assert.deepEqual(p.texts('.plane:not(.untagged) span'), ['BAW178', 'EIN15K', 'FAR1']);
});
test('the map’s range, its ranges and whether it shows are asked for', () => {
  const p = open();
  p.named('5 NM').click();
  p.$('#map-toggle').click();
  p.type('#map-steps input', '2.5');
  p.fire('#map-steps input', 'change');
  p.type('#map-steps input', '3');
  p.fire('#map-steps input', 'input');
  p.fire('#map-steps input', 'change'); // two alike
  assert.match(p.$('#map-help').textContent!, /four different/);
  assert.deepEqual(p.maps, [
    { shown: true, rangesNm: [1, 3, 5, 10], rangeNm: 5 }, { shown: false, rangesNm: [1, 3, 5, 10], rangeNm: 3 }, { shown: true, rangesNm: [2.5, 3, 5, 10], rangeNm: 3 },
  ]);
  p.show({ map: { shown: false, rangesNm: [2.5, 3, 5, 10], rangeNm: 3 } });
  assert.ok(p.$('#map').hidden);
  assert.equal(p.$('#map-toggle').textContent, 'Show map');
});
