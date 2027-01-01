import assert from 'node:assert/strict';
import { afterEach, test } from 'node:test';
import { JSDOM } from 'jsdom';
import type { UIPhone, UIState } from '../../protocol/generated/ui/messages';
import html from '../src/index.html';
import { qr } from '../src/qr';
import { openPage } from '../src/page';
import { openRemote } from '../src/remote';
import { aircraft, following, state } from './state';

const phone = (extra: Partial<UIPhone> = {}): UIPhone => ({ on: true, address: 'http://192.168.1.20:52706', code: '012345', connected: 0, paired: 0, failure: null, ...extra });
const key = 'a'.repeat(32);
const settle = () => new Promise((done) => setTimeout(done));

function openWindow() {
  const { document } = new JSDOM(html).window;
  const asked: string[] = [];
  const page = openPage(document, { ask: (command) => asked.push(command), setMap() {}, setTheme() {}, colourFrame() {}, systemDark: Object.assign(new EventTarget(), { matches: false }) });
  const menu = document.getElementById('phones')!;
  return {
    asked, menu,
    show: (it: UIPhone | null) => page.received(state({ phone: it })),
    buttons: () => [...menu.querySelectorAll<HTMLElement>('.buttons button')].filter((b) => !b.hidden),
  };
}

// Or their timers would keep a failed run going.
const opened: { close(): void }[] = [];
afterEach(() => { for (const window of opened.splice(0)) window.close(); });

/** A phone's browser, with Spyglass played by the test. */
function openPhone({ hash = '', stored = '', narrow = true } = {}) {
  const { window } = new JSDOM(html, { url: `http://192.168.1.20:52706/${hash}`, pretendToBeVisual: true });
  opened.push(window);
  if (stored) window.localStorage.setItem('spyglass-key', stored);
  const sockets: FakeSocket[] = [];
  class FakeSocket extends window.EventTarget {
    sent: Record<string, unknown>[] = [];
    constructor(readonly url: string) { super(); sockets.push(this); }
    send(text: string) { this.sent.push(JSON.parse(text)); }
    closed = false;
    close() { this.closed = true; }
    says(message: object) { this.dispatchEvent(new window.MessageEvent('message', { data: JSON.stringify(message) })); }
    drops() { this.dispatchEvent(new window.Event('close')); }
    welcome(extra: object = {}) { this.dispatchEvent(new window.Event('open')); this.says({ v: 2, type: 'phoneWelcome', run: 'one', key: null, refused: null, ...extra }); }
  }
  const media = Object.assign(new window.EventTarget(), { matches: narrow });
  const win = Object.assign(window, { WebSocket: FakeSocket, matchMedia: (query: string) => (query.includes('dark') ? Object.assign(new window.EventTarget(), { matches: false }) : media) });
  openRemote(win as unknown as Window & typeof globalThis);
  const $ = <T extends HTMLElement>(selector: string) => window.document.querySelector<T>(selector)!;
  return {
    window, sockets, $, media,
    last: () => sockets.at(-1)!,
    kept: () => window.localStorage.getItem('spyglass-key'),
    type: (code: string) => { $<HTMLInputElement>('#code').value = code; $('#connect').dispatchEvent(new window.Event('submit', { cancelable: true })); },
  };
}
const news = (extra: Partial<UIState> = {}) => state({ nearby: [aircraft('BAW178')], ...extra });

test('the window offers phones, and shows how to connect one', () => {
  const p = openWindow();
  p.show(phone({ on: false, address: null, code: null }));
  assert.deepEqual(p.buttons().map((b) => b.textContent), ['Turn on']);
  p.buttons()[0]!.click();
  p.show(phone());
  assert.ok(p.menu.querySelector('.qr svg'));
  assert.match(p.menu.textContent!, /open 192\.168\.1\.20:52706 there and type 012 345/);
  p.show(phone({ code: null, connected: 1, paired: 2 }));
  assert.match(p.menu.textContent!, /1 device is connected/);
  for (const button of p.buttons()) button.click();
  assert.deepEqual(p.asked, ['phone on', 'phone', 'phone forget', 'phone off']);
  p.show(phone({ code: null, failure: 'TCP port 52706 can’t be used' }));
  assert.match(p.menu.textContent!, /No phone can connect: TCP port/);
  p.show(null);
  assert.ok(p.menu.hidden);
});
test('the picture has a QR code’s shape, and too long a text is refused', () => {
  const rows = qr('http://192.168.1.20:52706/#012345');
  assert.equal(rows.length, 29);
  for (const [r, c] of [[0, 0], [0, 22], [22, 0]] as const) assert.deepEqual(rows[r]!.slice(c, c + 7), Array(7).fill(true));
  assert.throws(() => qr('x'.repeat(54)), /UI-QR/);
});
test('a new device asks for the code, and keeps the key it is given', () => {
  const p = openPhone();
  assert.ok(!p.$('#connect').hidden && !p.sockets.length);
  p.type('12');
  assert.equal(p.sockets.length, 0);
  p.type('123 456');
  assert.equal(p.last().url, 'ws://192.168.1.20:52706/ws');
  p.last().welcome({ key });
  assert.deepEqual(p.last().sent[0], { v: 2, type: 'phoneHello', code: '123456', key: null });
  assert.ok(p.$('#connect').hidden);
  assert.equal(p.kept(), key);
});
test('a wrong code says why, and can be typed again', () => {
  const p = openPhone();
  p.type('123456');
  p.last().welcome({ refused: 'That isn’t the code' });
  p.last().drops();
  assert.equal(p.$('#connect-note').textContent, 'That isn’t the code');
  p.type('654321');
  p.last().drops();
  assert.match(p.$('#connect-note').textContent!, /Can’t reach Spyglass/);
});
test('the code in the picture is used at once, and leaves the address', () => {
  const p = openPhone({ hash: '#123456' });
  p.last().welcome({ key });
  assert.equal(p.last().sent[0]!.code, '123456');
  assert.equal(p.window.location.hash, '');
});
test('a key that Spyglass forgot gives way to the code in the picture', () => {
  const p = openPhone({ hash: '#123456', stored: key });
  p.last().welcome({ refused: 'unknown' });
  assert.equal(p.sockets.length, 2);
  p.last().welcome({ key: 'b'.repeat(32) });
  assert.deepEqual([p.last().sent[0]!.code, p.kept()], ['123456', 'b'.repeat(32)]);
});
test('a device just paired with a code comes back by itself, with its key', () => {
  const p = openPhone();
  p.type('123456');
  p.last().welcome({ key });
  p.last().says(news());
  p.last().drops(); // the phone's screen went off
  assert.ok(p.$('#connect').hidden && !p.$('#gone').hidden);
  p.window.document.dispatchEvent(new p.window.Event('visibilitychange'));
  assert.equal(p.sockets.length, 2);
  p.last().welcome();
  assert.deepEqual([p.last().sent[0]!.code, p.last().sent[0]!.key], [null, key]);
  assert.ok(p.$('#gone').hidden && p.$('#connect').hidden);
});
test('a connection that has gone quiet while asleep is replaced on waking', (t) => {
  const p = openPhone({ stored: key });
  p.last().welcome();
  const old = p.last();
  const wake = () => p.window.document.dispatchEvent(new p.window.Event('visibilitychange'));
  wake();
  assert.equal(p.sockets.length, 1);
  const now = Date.now();
  t.mock.method(Date, 'now', () => now + 8_000);
  wake();
  assert.equal(p.sockets.length, 2);
  assert.ok(old.closed);
});
test('a device that Spyglass forgot asks for a code again', () => {
  const p = openPhone({ stored: key });
  p.last().welcome({ refused: 'unknown' });
  assert.ok(!p.$('#connect').hidden);
  assert.equal(p.kept(), null);
});
test('a paired device shows Spyglass, asks it, and says when it is gone', () => {
  const p = openPhone({ stored: key });
  p.last().welcome();
  assert.equal(p.last().sent[0]!.key, key);
  p.last().says(news({ camera: 'free' }));
  p.$('#hold').click();
  assert.equal(p.last().sent[1]!.command, 'acquire');
  p.last().drops();
  assert.ok(!p.$('#gone').hidden);
  p.$('#hold').click(); // to nobody
  p.window.document.dispatchEvent(new p.window.Event('visibilitychange'));
  assert.equal(p.sockets.length, 2);
  p.last().welcome();
  assert.ok(p.$('#gone').hidden);
});
test('colours and the hidden map are the device’s own, and the ranges are shared', () => {
  const p = openPhone({ stored: key, narrow: false });
  p.last().welcome();
  p.last().says(news({ theme: 'dark' }));
  assert.ok(!p.$('html').classList.contains('dark') && !p.$('#map').hidden);
  p.$('#map-toggle').click();
  assert.ok(p.$('#map').hidden);
  assert.deepEqual(p.last().sent.at(-1)!.map, { shown: true, rangesNm: [1, 3, 5, 10], rangeNm: 3 });
  [...p.window.document.querySelectorAll<HTMLElement>('#theme .choice')].find((b) => b.textContent === 'Dark')!.click();
  assert.ok(p.$('html').classList.contains('dark'));
  assert.equal(p.last().sent.at(-1)!.theme, null);
});
test('a phone shows one part at a time, and its map even if a tablet’s was hidden', async () => {
  const p = openPhone({ stored: key });
  p.window.localStorage.setItem('spyglass-map', 'hidden');
  p.last().welcome();
  p.last().says(news({ map: { shown: false, rangesNm: [1, 3, 5, 10], rangeNm: 3 } }));
  await settle();
  assert.ok(p.$('body').matches('.phone[data-tab="map"]') && !p.$('#map').hidden && !p.$('#tabs').hidden);
  p.$('.tab:nth-child(3)').click();
  assert.equal(p.$('body').dataset.tab, 'views');
  assert.equal(p.$('.tab[aria-current]').textContent, 'Views');
  p.$('#edit').click();
  assert.ok(p.$('body').matches('.editing') && p.$('#edit').textContent === 'Done');
  p.$('.step:last-child').click();
  assert.equal(p.last().sent.at(-1)!.command, 'range 6');
});
test('the buttons keep their whole names where a phone shows one word', () => {
  const p = openPhone({ stored: key });
  p.last().welcome();
  p.last().says(news({ following: following(), moved: true }));
  assert.deepEqual(['#centre', '#stop', '#hold'].map((id) => p.$(id).textContent), ['Centre', 'Stop following', 'Release camera']);
  assert.deepEqual(['#stop', '#hold'].map((id) => p.$(id).firstChild!.textContent), ['Stop', 'Release']);
});
