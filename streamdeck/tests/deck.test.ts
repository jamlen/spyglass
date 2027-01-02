import assert from 'node:assert/strict';
import { test } from 'node:test';
import { Deck, freeName, spoken, type Face } from '../src/deck';
import { layouts } from '../src/layouts';
import { byDistance, keep } from '../src/slots';
import { keysOf, status } from './status';

const layout = (file: string) => keysOf(layouts.find((l) => l.file === file)!.keys);
const XL = layout('Spyglass XL');
const FIFTEEN = layout('Spyglass');

test('a key asks for the command its face shows', () => {
  const deck = new Deck();
  deck.draw(FIFTEEN, status());
  assert.deepEqual(deck.press('0,0', false, 15), { ask: { command: 'release' } });
  assert.deepEqual(deck.press('4,1', false, 15), { ask: { command: 'autozoom wide' } });
  assert.deepEqual(deck.press('0,2', false, 15), { ask: { command: 'labels active' } });
  assert.deepEqual(deck.press('4,2', false, 15), { ask: { command: 'cinematic off' } });
  assert.deepEqual(deck.press('1,1', false, 15), { ask: { press: { lookRight: -1, lookUp: 0, zoomIn: 0 } } });
});

test("the auto-zoom key and dial go back and forth, wide being the link's on", () => {
  for (const press of [(deck: Deck) => deck.press('4,1', false, 15), (deck: Deck, s: ReturnType<typeof status>) => deck.push('dial-zoom', s)]) {
    const deck = new Deck();
    const next = (now: 'off' | 'on' | 'spotter') => {
      const s = status({ autoZoom: now });
      deck.draw(FIFTEEN, s);
      return (press(deck, s).ask as { command: string }).command;
    };
    assert.deepEqual((['off', 'on', 'spotter', 'on', 'off', 'on'] as const).map(next), ['wide', 'spotter', 'wide', 'off', 'wide', 'spotter'].map((to) => `autozoom ${to}`));
  }
  // Already wide when the plugin starts.
  const deck = new Deck();
  deck.draw(FIFTEEN, status({ autoZoom: 'on' }));
  assert.deepEqual(deck.press('4,1', false, 15), { ask: { command: 'autozoom spotter' } });
});

test('without Spyglass every key is dim or black, and a press is refused', () => {
  const deck = new Deck();
  const faces = deck.draw(XL, null);
  for (const [id, face] of faces) {
    assert.ok(face.dim || face.art === '', id);
    assert.equal(deck.press(id, false, 32).ask, undefined);
  }
  assert.deepEqual(deck.press('0,0', false, 32), { refused: true });
});

test('keys that move the camera are dim until it is held', () => {
  const faces = new Deck().draw(FIFTEEN, status({ camera: 'free' }));
  assert.ok(faces.get('2,0')!.dim);
  assert.ok(faces.get('3,0')!.dim);
  assert.ok(!faces.get('0,0')!.dim);
});

test('holding Following stops following, and a short press opens the page of aircraft', () => {
  const deck = new Deck();
  deck.draw(FIFTEEN, status());
  assert.deepEqual(deck.press('1,0', true, 15), { ask: { command: 'none' } });
  assert.deepEqual(deck.press('1,0', false, 15), {});
  deck.draw(FIFTEEN, status());
  assert.deepEqual(deck.press('1,0', false, 15), { ask: { command: 'none' } });
  // Back on the user's keys after the choice.
  deck.draw(FIFTEEN, status());
  assert.deepEqual(deck.press('0,0', false, 15), { ask: { command: 'release' } });
});

test('the page of views has Back and Save first, and moves the camera to the one pressed', () => {
  const deck = new Deck();
  deck.draw(FIFTEEN, status());
  deck.press('4,0', false, 15);
  deck.draw(FIFTEEN, status());
  assert.deepEqual(deck.press('1,0', false, 15), { ask: { command: 'position save EGLL view-2' } });
  deck.draw(FIFTEEN, status());
  deck.press('4,0', false, 15);
  deck.draw(FIFTEEN, status());
  assert.deepEqual(deck.press('2,0', false, 15), { ask: { command: 'acquire EGLL tower' } });
});

test('a page with more than fits has More, which comes round again', () => {
  const deck = new Deck();
  const mini = layout('Spyglass Mini');
  deck.draw(mini, status());
  deck.press('0,1', false, 6);
  const seen: string[] = [];
  for (let part = 0; part < 4; ++part) {
    deck.draw(mini, status());
    const act = deck.face('2,0')!.act;
    seen.push(act && 'command' in act ? act.command! : '');
    deck.press('2,1', false, 6);
  }
  assert.deepEqual(seen, ['acquire EGLL tower', 'acquire EGLL runway-09l', 'acquire EGLL maintenance', 'acquire EGLL tower']);
});

test('on the XL the last view and aircraft keys open the rest', () => {
  const deck = new Deck();
  const faces = deck.draw(XL, status());
  assert.deepEqual(faces.get('4,0')!.act, { command: 'acquire EGLL tower' });
  assert.deepEqual(faces.get('7,1')!.act, { page: 'views' });
  assert.deepEqual(faces.get('4,2')!.act, { command: 'track EZY82KP' });
  assert.deepEqual(faces.get('7,3')!.act, { page: 'stand' });
});

const commands = (faces: ReadonlyMap<string, Face>) => [...faces.values()].flatMap((f) => (f.act && 'command' in f.act ? [f.act.command] : [])).filter((c) => c?.startsWith('track'));

test('aircraft on stand are only in their folder, and Back leaves it', () => {
  const deck = new Deck();
  const s = status();
  assert.deepEqual(commands(deck.draw(XL, s)), ['EZY82KP', 'DLH4F', 'UAE1', 'KLM12', 'SHT8', 'RYR99', 'EIN5C'].map((c) => `track ${c}`));
  deck.press('7,3', false, 32);
  assert.deepEqual(commands(deck.draw(XL, s)), ['track BAW31A', 'track VIR3N']);
  assert.deepEqual(deck.face('0,0')!.act, { page: 'main' });
});

test('with more on the move than keys, the folder is first on the page of them all', () => {
  const deck = new Deck();
  const s = status();
  s.nearby.push(...['A1', 'A2'].map((callsign) => ({ ...s.nearby[1]!, callsign })));
  assert.deepEqual(deck.draw(XL, s).get('7,3')!.act, { page: 'nearby' });
  deck.press('7,3', false, 32);
  assert.deepEqual(deck.draw(XL, s).get('2,0')!.act, { page: 'stand' });
  assert.equal(commands(deck.draw(XL, s)).length, 9);
  deck.press('2,0', false, 32);
  assert.deepEqual(deck.draw(XL, s).get('0,0')!.act, { page: 'nearby' });
});

test('one that starts to taxi leaves the folder for the aircraft keys', () => {
  const s = status();
  s.nearby[0]!.phase = 'taxi';
  assert.deepEqual(new Deck().draw(XL, s).get('4,2')!.act, { command: 'track BAW31A' });
});

const TWO_AIRPORTS = () => {
  const s = status({ airport: 'EGCC', at: null });
  s.views = [
    ...s.views.slice(0, 3),
    ...['tower', 'pier-1'].map((name) => ({ icao: 'EGCC', name, headingDeg: 0 })),
    { icao: 'EGSS', name: 'tower', headingDeg: 0 },
  ];
  return s;
};

test('the main page has only the views of the airport the camera is at', () => {
  const faces = new Deck().draw(XL, TWO_AIRPORTS());
  const acts = ['4,0', '5,0', '6,0', '7,0', '4,1', '5,1', '6,1', '7,1'].map((id) => faces.get(id)!.act);
  assert.deepEqual(acts, [{ command: 'acquire EGCC tower' }, { command: 'acquire EGCC pier-1' }, null, null, null, null, null, { page: 'views' }]);
});

test('away from every airport the main page offers no view, only All views', () => {
  const faces = new Deck().draw(XL, { ...TWO_AIRPORTS(), airport: null });
  assert.equal(faces.get('4,0')!.act, null);
  assert.deepEqual(faces.get('7,1')!.act, { page: 'views' });
});

test('All views has a folder for each airport, the one the camera is at first', () => {
  const deck = new Deck();
  const s = TWO_AIRPORTS();
  const act = (id: string) => deck.draw(XL, s).get(id)!.act;
  deck.draw(XL, s);
  deck.press('7,1', false, 32);
  assert.deepEqual([act('2,0'), act('3,0'), act('4,0'), act('5,0')], [
    { page: 'views', airport: 'EGCC' },
    { page: 'views', airport: 'EGLL' },
    { page: 'views', airport: 'EGSS' },
    null,
  ]);
  deck.press('4,0', false, 32);
  assert.deepEqual(act('2,0'), { command: 'acquire EGSS tower' });
  assert.equal(act('3,0'), null);
  assert.equal(act('1,0'), null); // Save view is for the airport the camera is at.
  deck.press('0,0', false, 32);
  assert.deepEqual(act('2,0'), { page: 'views', airport: 'EGCC' });
  deck.press('0,0', false, 32);
  assert.deepEqual(act('0,0'), { command: 'release' });
});

test("the Views key opens this airport's folder, and Next view stays there", () => {
  const deck = new Deck();
  const s = TWO_AIRPORTS();
  deck.draw(FIFTEEN, s);
  deck.press('4,0', false, 15);
  assert.deepEqual(deck.draw(FIFTEEN, s).get('2,0')!.act, { command: 'acquire EGCC tower' });
  assert.deepEqual(deck.once('next-view', { ...s, at: { icao: 'EGCC', name: 'pier-1' } }), { ask: { command: 'acquire EGCC tower' } });
  assert.deepEqual(deck.once('next-view', { ...s, airport: null }), { refused: true });
});

test('the aircraft keys go by distance from the camera, and follow it as it changes', () => {
  const deck = new Deck();
  deck.draw(XL, status());
  const s = status();
  const last = s.nearby.at(-1)!;
  last.distanceNm = 0;
  assert.deepEqual(deck.draw(XL, s).get('4,2')!.act, { command: `track ${last.callsign}` });
});

test('on the page of all aircraft, each keeps its key while it is open', () => {
  const deck = new Deck();
  const s = status();
  deck.draw(XL, s);
  deck.press('1,0', false, 32);
  const first = deck.draw(XL, s).get('3,0')!.act;
  assert.deepEqual(first, { command: 'track EZY82KP' });
  s.nearby.at(-1)!.distanceNm = 0;
  assert.deepEqual(deck.draw(XL, s).get('3,0')!.act, first);
});

test("an aircraft's key and Following say where it is in its flight", () => {
  const art = (phase: 'stand' | 'taxi' | 'departing' | 'approach' | 'flying' | null) => {
    const s = status();
    s.nearby = [{ ...s.nearby[0]!, phase }];
    s.following!.phase = phase;
    const faces = new Deck().draw(XL, s);
    return [faces.get('4,2')!.art, faces.get('1,0')!.art];
  };
  for (const key of [0, 1]) assert.equal(new Set((['stand', 'taxi', 'departing', 'approach', 'flying', null] as const).map((p) => art(p)[key])).size, 6);
});

test('a pedal has too few keys for a page', () => {
  const deck = new Deck();
  const keys = [{ id: 'a', key: 'views' as const, row: 0, column: 0 }];
  deck.draw(keys, status());
  assert.deepEqual(deck.press('a', false, 1), { refused: true });
});

test('Next view and Next aircraft go round', () => {
  const deck = new Deck();
  const last = status({ at: { icao: 'EGLL', name: 'view-1' } as never, following: null });
  deck.draw(layout('Spyglass Pedal'), last);
  assert.deepEqual(deck.press('0,0', false, 3), { ask: { command: 'acquire EGLL tower' } });
  assert.deepEqual(deck.press('1,0', false, 3), { ask: { command: 'track EZY82KP' } });
});

test('a dial picks an aircraft, and a push follows it', () => {
  const deck = new Deck();
  assert.deepEqual(deck.turn('dial-aircraft', 2, false, status({ following: { ...status().following!, callsign: 'EZY82KP' } })), {});
  assert.deepEqual(deck.push('dial-aircraft', status()), { ask: { command: 'track UAE1' } });
  assert.deepEqual(deck.push('dial-aircraft', status()), {});
  assert.deepEqual(deck.turn('dial-look', -3, true, status()), { ask: { press: { lookRight: 0, lookUp: -3, zoomIn: 0 } } });
  assert.deepEqual(deck.turn('dial-zoom', 1, false, status({ camera: 'free' })), { refused: true });
});

test('aircraft are asked for only while something shows them', () => {
  const deck = new Deck();
  assert.ok(deck.showsNearby(XL, []));
  const others = FIFTEEN.filter((k) => k.key !== 'following');
  assert.ok(!deck.showsNearby(others, []));
  deck.draw(others, status());
  deck.press('0,1', false, 14);
  assert.ok(deck.showsNearby(others, []));
});

test('a multi-action runs a command but opens no page', () => {
  const deck = new Deck();
  assert.deepEqual(deck.once('camera', status({ camera: 'free' })), { ask: { command: 'acquire' } });
  assert.deepEqual(deck.once('views', status()), { refused: true });
});

test('Save view takes the first free name at that airport', () => {
  assert.equal(freeName([], 'EGLL'), 'view-1');
  assert.equal(freeName(status().views, 'EGLL'), 'view-2');
  assert.equal(freeName(status().views, 'EGKK'), 'view-1');
});

test('those as far away as each other keep their order', () => {
  const all = [{ callsign: 'A', distanceNm: 1 }, { callsign: 'B', distanceNm: 1 }, { callsign: 'C', distanceNm: 0.9 }];
  assert.deepEqual(byDistance([], all), ['C', 'A', 'B']);
  assert.deepEqual(byDistance(['B', 'A'], all), ['C', 'B', 'A']);
});

test('keys keep who they had, and others take those left over', () => {
  assert.deepEqual(keep(['A', 'B'], ['C', 'B', 'A']), ['A', 'B', 'C']);
  assert.deepEqual(keep([], ['A', 'B', 'C']), ['A', 'B', 'C']);
  assert.deepEqual(keep(['A', 'B'], ['B']), [null, 'B']);
});

test("a view's name is written as a person would", () => {
  assert.deepEqual(['tower', 't5-roof', '27l-final', 'view-12', 'north_side_stands'].map(spoken), ['Tower', 'T5 roof', '27L final', 'View 12', 'North side stands']);
});

const folder = (filter: string, column = 0) => ({ id: `${column},9`, key: 'matching' as const, filter, row: 9, column });
const tiles = Array.from({ length: 32 }, (_, i) => ({ id: `t${i}`, key: 'tile' as const, row: Math.floor(i / 8), column: i % 8 }));
const tracks = (faces: ReadonlyMap<string, Face>) => [...faces.values()].map((f) => (f.act as { command?: string } | null)?.command).filter((c) => c?.startsWith('track'));

const vcps = () => {
  const s = status();
  s.nearby = ['VCP1', 'BAW2', 'VCP3', 'EZY4VCP', 'VCP5'].map((callsign, i) => ({ ...s.nearby[1]!, callsign, distanceNm: 1 + i, phase: i === 0 ? 'stand' : 'taxi' }));
  return s;
};

test('a key by callsign is a folder, even with one that matches, and opens a page of them all', () => {
  const deck = new Deck();
  const keys = [...FIFTEEN, folder('vcp'), folder('ezy, BAW2', 1), folder('EZY', 2)];
  const faces = deck.draw(keys, vcps());
  assert.deepEqual(faces.get('2,9')!.act, { page: 'matching', filter: 'EZY' });
  assert.deepEqual(deck.press('0,9', false, keys.length), {});
  // Those on stand last.
  assert.deepEqual(tracks(deck.draw(keys, vcps())), ['track VCP3', 'track VCP5', 'track VCP1']);
  assert.ok(deck.showsNearby([], []));
  assert.ok(new Deck().showsNearby([folder('VCP')], []));
});

test('a folder alone on its page opens on the profile of tiles, and leaves it after the choice', () => {
  const deck = new Deck();
  deck.draw([folder('VCP')], vcps());
  assert.deepEqual(deck.press('0,9', false, 1), { refused: true });
  const { tiles: opening } = deck.press('0,9', false, 1, true);
  assert.deepEqual(opening, { page: 'matching', filter: 'VCP' });
  deck.home();
  deck.open(opening!);
  assert.deepEqual(tracks(deck.draw(tiles, vcps())), ['track VCP3', 'track VCP5', 'track VCP1']);
  assert.deepEqual(deck.press('t2', false, 32), { ask: { command: 'track VCP3' }, leave: true });

  deck.open(opening!);
  deck.draw(tiles, vcps());
  assert.deepEqual(deck.press('t0', false, 32), { leave: true });
  // With no page open there is only the way out.
  const faces = [...deck.draw(tiles, vcps()).values()];
  assert.deepEqual(faces.map((f) => f.act).filter(Boolean), [{ page: 'main' }]);
});

test('Back from the folder on stand stays on the profile of tiles', () => {
  const deck = new Deck();
  deck.open({ page: 'nearby' });
  const s = vcps();
  deck.draw(tiles, s);
  assert.deepEqual(deck.press('t2', false, 32), {});
  assert.deepEqual(tracks(deck.draw(tiles, s)), ['track VCP1']);
  assert.deepEqual(deck.press('t0', false, 32), {});
  assert.deepEqual(tracks(deck.draw(tiles, s)), ['track BAW2', 'track VCP3', 'track EZY4VCP', 'track VCP5']);
});

test('a folder with none to show, or no callsign typed, is dim', () => {
  for (const filter of ['QFA', '', ' , ']) {
    const deck = new Deck();
    const face = deck.draw([folder(filter)], status()).get('0,9')!;
    assert.ok(face.dim && face.art);
    assert.deepEqual(deck.press('0,9', false, 32, true), { refused: true });
  }
});

test('in a multi-action, a key by callsign follows the first that matches', () => {
  assert.deepEqual(new Deck().once('matching', vcps(), 'VCP'), { ask: { command: 'track VCP3' } });
  assert.deepEqual(new Deck().once('matching', vcps(), 'QFA'), { refused: true });
});
