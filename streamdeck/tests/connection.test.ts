import assert from 'node:assert/strict';
import { EventEmitter } from 'node:events';
import { test } from 'node:test';
import { Connection, DECK_PORT, ORIGIN, type Socket } from '../src/connection';
import { launchArguments } from '../src/host';
import { status } from './status';

class FakeSocket extends EventEmitter {
  readyState = 0;
  sent: Record<string, unknown>[] = [];
  send(text: string) {
    this.sent.push(JSON.parse(text) as Record<string, unknown>);
  }
  close() {
    this.readyState = 3;
  }
  opens() {
    this.readyState = 1;
    this.emit('open');
  }
}

function setup() {
  const sockets: FakeSocket[] = [];
  const opened: string[] = [];
  const log: string[] = [];
  const at = { now: 0 };
  const connection = new Connection(
    DECK_PORT,
    (address, origin) => {
      opened.push(`${address} ${origin}`);
      const socket = new FakeSocket();
      sockets.push(socket);
      return socket as unknown as Socket;
    },
    () => true,
    () => {},
    (problem) => log.push(problem),
    () => at.now,
  );
  return { connection, sockets, opened, log, at };
}

test('it connects with its origin, and says at once what it shows', () => {
  const { connection, sockets, opened } = setup();
  connection.beat();
  assert.deepEqual(opened, [`ws://127.0.0.1:52704/ ${ORIGIN}`]);
  sockets[0]!.opens();
  assert.deepEqual(sockets[0]!.sent, [{ v: 2, type: 'deckRequest', seq: 0, nearby: true, command: null, press: null }]);
  assert.ok(connection.ask({ command: 'acquire' }));
  assert.equal(sockets[0]!.sent[1]!.command, 'acquire');
});

test('a status counts until Spyglass goes quiet, and then it connects again', () => {
  const { connection, sockets, at } = setup();
  connection.beat();
  sockets[0]!.opens();
  sockets[0]!.emit('message', JSON.stringify(status()));
  assert.equal(connection.status?.airport, 'EGLL');
  at.now = 3500;
  connection.beat();
  assert.equal(connection.status, null);
  assert.equal(sockets.length, 2);
  assert.ok(!connection.ask({ command: 'acquire' }));
});

test('Spyglass not running is no error, and is tried again', () => {
  const { connection, sockets, log, at } = setup();
  connection.beat();
  sockets[0]!.emit('error', new Error('connect ECONNREFUSED 127.0.0.1:52704'));
  sockets[0]!.emit('close');
  assert.deepEqual(log, []);
  at.now = 1000;
  connection.beat();
  assert.equal(sockets.length, 1);
  at.now = 2000;
  connection.beat();
  assert.equal(sockets.length, 2);
});

test("a status that can't be read is logged, and the keys go dim", () => {
  const { connection, sockets, log } = setup();
  connection.beat();
  sockets[0]!.opens();
  sockets[0]!.emit('message', '{"v":99}');
  assert.equal(connection.status, null);
  assert.match(log[0]!, /DECK-STATUS/);
});

test("the software's arguments are read by name", () => {
  assert.deepEqual(launchArguments(['node', 'plugin.js', '-port', '28196', '-pluginUUID', 'X', '-registerEvent', 'registerPlugin', '-info', '{"devices":[{"id":"D","type":2}]}']), {
    port: '28196',
    uuid: 'X',
    register: 'registerPlugin',
    devices: [{ id: 'D', type: 2 }],
  });
  assert.deepEqual(launchArguments(['-port', '1', '-pluginUUID', 'X', '-registerEvent', 'r', '-info', 'none']).devices, []);
  assert.throws(() => launchArguments([]), /DECK-ARGUMENTS/);
});
