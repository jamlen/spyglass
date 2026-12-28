import assert from 'node:assert/strict';
import { test } from 'node:test';
import { Connection, type Socket } from '../src/connection';

// Node has no WebSocket constants before version 22.
Object.assign(globalThis, { WebSocket: { CONNECTING: 0, OPEN: 1, CLOSED: 3 } });

class FakeSocket {
  readyState = 0;
  sent: string[] = [];
  onopen: (() => void) | null = null;
  onmessage: ((event: { data: string }) => void) | null = null;
  onclose: (() => void) | null = null;
  send(text: string) {
    this.sent.push(text);
  }
  close() {
    this.readyState = 3;
    this.onclose?.();
  }
  accept() {
    this.readyState = 1;
    this.onopen?.();
  }
}

function setUp() {
  const sockets: FakeSocket[] = [];
  const clock = { ms: 0 };
  const connection = new Connection(
    () => ({ site: 'Radar', reader: 'ok', callsign: 'BAW31A' }),
    () => {},
    () => {
      const socket = new FakeSocket();
      sockets.push(socket);
      return socket as unknown as Socket;
    },
    () => clock.ms,
  );
  return { sockets, clock, connection };
}

function connected() {
  const all = setUp();
  all.connection.beat();
  const socket = all.sockets[0]!;
  socket.accept();
  return { ...all, socket };
}

const status = (extra = {}) =>
  JSON.stringify({
    v: 2,
    type: 'browserStatus',
    seq: 0,
    tracking: 'BAW31A',
    reason: null,
    autoZoom: 'off',
    label: 'off',
    labelNote: null,
    camera: 'held',
    cameraAt: null,
    views: [],
    at: null,
    airport: null,
    answer: null,
    ...extra,
  });

function quietly(run: () => void) {
  const error = console.error;
  console.error = () => {};
  run();
  console.error = error;
}

test('the selection is sent as soon as it connects', () =>
  assert.deepEqual(JSON.parse(connected().socket.sent[0]!), {
    v: 2,
    type: 'browserSelection',
    seq: 0,
    site: 'Radar',
    reader: 'ok',
    callsign: 'BAW31A',
  }));

test('each beat sends the selection again', () => {
  const { connection, socket } = connected();
  connection.beat();
  assert.equal(JSON.parse(socket.sent[1]!).seq, 1);
});

test("Spyglass's status is kept", () => {
  const { connection, socket } = connected();
  socket.onmessage?.({ data: status() });
  assert.equal(connection.status?.tracking, 'BAW31A');
});

test('a status that cannot be read, as from an older Spyglass, says why', () => {
  const { connection, socket } = connected();
  quietly(() => socket.onmessage?.({ data: '{"v":2}' }));
  assert.equal(connection.status, null);
  assert.match(connection.problem, /different versions/);
});

test('a status of another version says so', () => {
  const { connection, socket } = connected();
  quietly(() => socket.onmessage?.({ data: status({ v: 9 }) }));
  assert.equal(connection.status, null);
  assert.match(connection.problem, /different versions/);
});

test("Spyglass is looked for before it is said that it isn't running", () => {
  const { connection, sockets } = setUp();
  connection.beat();
  assert.equal(connection.problem, 'Looking for Spyglass');
  sockets[0]!.close();
  assert.equal(connection.problem, "Spyglass isn't running");
});

test('a choice in the menu is sent with what was not chosen as null', () => {
  const { connection, socket } = connected();
  connection.request({ label: 'active' });
  assert.deepEqual(JSON.parse(socket.sent[1]!), {
    v: 2,
    type: 'browserRequest',
    seq: 1,
    hold: null,
    load: null,
    save: null,
    autoZoom: null,
    label: 'active',
  });
});

test('a failed connection is tried again after 2 s', () => {
  const { connection, sockets, clock } = setUp();
  connection.beat();
  sockets[0]!.close();
  clock.ms = 1999;
  connection.beat();
  assert.equal(sockets.length, 1);
  clock.ms = 2000;
  connection.beat();
  assert.equal(sockets.length, 2);
});

test('a connection quiet for over 3 s is replaced', () => {
  const { connection, sockets, clock } = connected();
  clock.ms = 3001;
  connection.beat();
  assert.equal(sockets.length, 2);
});

test('a dropped connection forgets the status', () => {
  const { connection, socket } = connected();
  socket.onmessage?.({ data: status() });
  connection.drop();
  assert.equal(connection.status, null);
});
