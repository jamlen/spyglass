// Joins the Stream Deck's software to Spyglass: key presses in, faces and requests out.
import WebSocket from 'ws';
import { actions, dialOf, keyOf, PLUGIN, TILE, type ActionId, type DialId, type KeyId } from './actions';
import { keySvg } from './art';
import { Connection, DECK_PORT, DOCK_PORT } from './connection';
import { Deck, type Key, type Opening, type Outcome } from './deck';
import { Host, type DeviceInfo, type HostEvent } from './host';
import { tileLayouts } from './layouts';

/** Set by build.mjs: whether this is the build for Mirabox's software. */
declare const STREAM_DOCK: boolean;

const HOLD_MS = 500;
const REPEAT_AFTER_MS = 400;
const REPEAT_EVERY_MS = 120;

/** One Stream Deck, and Spyglass's keys and dials on it now, by their `context`. */
interface Device extends DeviceInfo {
  id: string;
  deck: Deck;
  keys: Map<string, Key & { sent: string }>;
  dials: Map<string, { dial: DialId; sent: string; turned: boolean }>;
  /** What to open once the profile of tiles is there. */
  opening?: Opening;
}

const devices = new Map<string, Device>();
// The keys held down, by their `context`: what happens if they stay so.
const timers = new Map<string, NodeJS.Timeout>();

const connection = new Connection(
  STREAM_DOCK ? DOCK_PORT : DECK_PORT,
  (address, origin) => new WebSocket(address, { origin }),
  () => [...devices.values()].some((d) => d.deck.showsNearby([...d.keys.values()], [...d.dials.values()].map((each) => each.dial))),
  () => devices.forEach(draw),
  (problem) => host.log(problem),
);

function deviceOf(id: string): Device {
  const device = devices.get(id) ?? { id, deck: new Deck(), keys: new Map(), dials: new Map() };
  devices.set(id, device);
  return device;
}

const slots = (device: Device): number => (device.size ? device.size.columns * device.size.rows : 0);

/** The profile a page opens on, if the user's own page has too few of Spyglass's keys for it. */
function tilesFor(device: Device): string | undefined {
  if (STREAM_DOCK || device.keys.size >= slots(device) / 2) return undefined;
  const layout = tileLayouts.find((l) => l.type === device.type);
  return layout && `profiles/${layout.file}`;
}

/** Draws what has changed since it was last sent. */
function draw(device: Device): void {
  const all = [...device.keys.values()];
  // As one profile takes the other's place, the keys of both may be here, and the tiles come one at a time.
  const tiles = all.filter((key) => key.key === TILE);
  if (tiles.length > 0 && tiles.length < slots(device)) return;
  for (const [context, face] of device.deck.draw(tiles.length > 0 ? tiles : all, connection.status)) {
    const key = device.keys.get(context)!;
    const image = keySvg(face.art, face.dim);
    if (image !== key.sent) host.setImage(context, image);
    key.sent = image;
  }
  for (const [context, dial] of device.dials) {
    const image = device.deck.dial(dial.dial, connection.status);
    if (image !== dial.sent) host.setDial(context, image);
    dial.sent = image;
  }
}

function carryOut(outcome: Outcome, context: string, device: Device): void {
  if (outcome.refused || (outcome.ask && !connection.ask(outcome.ask))) host.alert(context);
  if (outcome.tiles) {
    device.opening = outcome.tiles;
    host.switchTo(device.id, tilesFor(device));
  }
  if (outcome.leave) host.switchTo(device.id);
  draw(device);
}

const stopTimer = (context: string): boolean => {
  clearTimeout(timers.get(context));
  return timers.delete(context);
};

function after(ms: number, context: string, then: () => void): void {
  timers.set(
    context,
    setTimeout(() => {
      timers.delete(context);
      then();
    }, ms),
  );
}

function keyDown(context: string, device: Device): void {
  const press = (held: boolean) => carryOut(device.deck.press(context, held, device.keys.size, tilesFor(device) !== undefined), context, device);
  stopTimer(context);
  const face = device.deck.face(context);
  // Whether it is pressed or held is known once it is let go, or after a while.
  if (face?.held && !face.dim) return after(HOLD_MS, context, () => press(true));
  press(false);
  if (!face?.repeats || face.dim) return;
  const again = () => {
    press(false);
    after(REPEAT_EVERY_MS, context, again);
  };
  after(REPEAT_AFTER_MS, context, again);
}

function keyUp(context: string, device: Device): void {
  const waiting = stopTimer(context);
  if (waiting && device.deck.face(context)?.held) carryOut(device.deck.press(context, false, device.keys.size, tilesFor(device) !== undefined), context, device);
}

function keyEvent(event: string, key: KeyId | typeof TILE, context: string, device: Device, payload: NonNullable<HostEvent['payload']>): void {
  const filter = payload.settings?.filter;
  if (payload.isInMultiAction) {
    if (event === 'keyDown' && key !== TILE) carryOut(device.deck.once(key, connection.status, filter), context, device);
    return;
  }
  switch (event) {
    case 'willAppear':
      if (!payload.coordinates) return;
      if (key === TILE && device.opening) {
        device.deck.open(device.opening);
        delete device.opening;
      }
      device.keys.set(context, { id: context, key, filter, ...payload.coordinates, sent: '' });
      draw(device);
      connection.ask({});
      return;
    case 'didReceiveSettings': {
      const changed = device.keys.get(context);
      if (!changed) return;
      stopTimer(context);
      changed.key = key;
      changed.filter = filter;
      draw(device);
      connection.ask({});
      return;
    }
    case 'willDisappear':
      stopTimer(context);
      device.keys.delete(context);
      // Another profile or page of the user's: Spyglass's own page doesn't wait there.
      if (device.keys.size === 0) device.deck.home();
      else if (key === TILE && ![...device.keys.values()].some((k) => k.key === TILE)) {
        device.deck.home();
        draw(device);
      }
      return;
    case 'keyDown':
      return keyDown(context, device);
    case 'keyUp':
      return keyUp(context, device);
  }
}

function dialEvent(event: string, dial: DialId, context: string, device: Device, payload: NonNullable<HostEvent['payload']>): void {
  const shown = device.dials.get(context);
  const push = () => carryOut(device.deck.push(dial, connection.status), context, device);
  switch (event) {
    case 'willAppear':
      device.dials.set(context, { dial, sent: '', turned: false });
      draw(device);
      connection.ask({});
      return;
    case 'didReceiveSettings':
      if (!shown) return;
      shown.dial = dial;
      draw(device);
      return;
    case 'willDisappear':
      device.dials.delete(context);
      return;
    case 'dialDown':
      if (shown) shown.turned = false;
      return;
    case 'dialRotate':
      if (shown) shown.turned = true;
      return carryOut(device.deck.turn(dial, payload.ticks ?? 0, payload.pressed ?? false, connection.status), context, device);
    case 'dialUp':
      if (!shown?.turned) push();
      return;
    case 'touchTap':
      return push();
  }
}

const host = new Host(process.argv, ({ event, action, context, device: id = '', deviceInfo, payload = {} }) => {
  if (event === 'deviceDidConnect') Object.assign(deviceOf(id), { size: deviceInfo?.size, type: deviceInfo?.type });
  if (!action?.startsWith(`${PLUGIN}.`) || !context) return;
  const name = action.slice(PLUGIN.length + 1);
  const device = deviceOf(id);
  if (name === TILE) return keyEvent(event, TILE, context, device, payload);
  if (!(name in actions)) return;
  if (payload.controller === 'Encoder' || device.dials.has(context)) dialEvent(event, dialOf(name as ActionId, payload.settings), context, device, payload);
  else keyEvent(event, keyOf(name as ActionId, payload.settings), context, device, payload);
});

for (const { id, size, type } of host.devices) Object.assign(deviceOf(id), { size, type });
connection.beat();
setInterval(() => connection.beat(), 1000);
